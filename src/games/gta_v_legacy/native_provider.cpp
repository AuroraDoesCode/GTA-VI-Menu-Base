#include "games/gta_v_legacy/entry.hpp"
#include "games/gta_v_legacy/backend.hpp"
#include "games/gta_v_legacy/retry.hpp"
#include "games/gta_v_legacy/script_hook.hpp"
#include "games/gta_v_legacy/table_probe.hpp"
#include "core/host_profile.hpp"
#include <Windows.h>
#include <MinHook.h>
#include <intrin.h>
#include <optional>
#include <span>
#include <string>
#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <iterator>
#include <mutex>
#include <string_view>
#include <thread>


namespace aurora {
namespace {
using namespace legacy;
Backend bridge;


constexpr std::array<unsigned char, 21> sig{0x48, 0x8D, 0x0D, 0, 0, 0, 0, 0x48, 0x8B, 0x14, 0xFA,
                                            0xE8, 0,    0,    0, 0, 0x48, 0x85, 0xC0, 0x75, 0x0A};
constexpr std::array<bool, 21> fixed{true,  true, true, false, false, false, false, true,  true,  true, true,
                                     true,  false, false, false, false, true, true,  true,  true,  true};
constexpr auto startup_delay = std::chrono::seconds(15);
using GetHandler = std::uintptr_t (*)(void* table, std::uint64_t hash);
struct Range {
    std::uintptr_t begin = 0, end = 0;
};
struct Shared {
    std::mutex mutex;
    std::condition_variable wake;
    bool stop = false;
};


Shared* shared = new Shared;
std::mutex install_mutex;
bool installed = false;
void (*logger)(const char*) noexcept = nullptr;
std::array<Range, 16> ranges{};
std::size_t range_count = 0;
std::uintptr_t image_base = 0, image_end = 0, table_address = 0;
GetHandler get_handler = nullptr;
std::atomic_bool resolver_fault{false};
Retry retry;


using RunThreadsFn = bool (*)(std::uint32_t);
std::atomic_bool table_ready{false}, armed{false}, poisoned{false}, vm_seen{false}, story_seen{false};
std::atomic_flag callback_busy = ATOMIC_FLAG_INIT;
std::uintptr_t thread_array = 0;
Mode gameplay_mode = Mode::Off;
RunThreadsFn original_run = nullptr;
void* vm_target = nullptr;
Retry tick_retry;
const char* last_sample_status = nullptr;
void report(const char* s) noexcept {
    if (logger) logger(s);
}

template <class T> bool read_at(std::uintptr_t address, T& v) noexcept {
    SIZE_T got = 0;
    return address && ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(address), &v, sizeof(v), &got) &&
           got == sizeof(v);
}
bool readable_protect(DWORD p) noexcept {
    if (p & (PAGE_GUARD | PAGE_NOACCESS)) return false;
    switch (p & 0xff) {
    case PAGE_READONLY: case PAGE_READWRITE: case PAGE_WRITECOPY: case PAGE_EXECUTE_READ:
    case PAGE_EXECUTE_READWRITE: case PAGE_EXECUTE_WRITECOPY: return true;
    default: return false;
    }
}
bool readable(std::uintptr_t begin, std::uintptr_t end) noexcept {
    for (auto p = begin; p < end;) {
        MEMORY_BASIC_INFORMATION m{};
        if (!VirtualQuery(reinterpret_cast<void*>(p), &m, sizeof(m)) || m.State != MEM_COMMIT || !readable_protect(m.Protect))
            return false;
        const auto next = reinterpret_cast<std::uintptr_t>(m.BaseAddress) + m.RegionSize;
        if (next <= p) return false;
        p = next;
    }
    return true;
}
bool executable_page(std::uintptr_t p) noexcept {
    MEMORY_BASIC_INFORMATION m{};
    if (VirtualQuery(reinterpret_cast<void*>(p), &m, sizeof(m)) != sizeof(m) || m.State != MEM_COMMIT || (m.Protect & PAGE_GUARD))
        return false;
    const auto prot = m.Protect & 0xff;
    return prot == PAGE_EXECUTE || prot == PAGE_EXECUTE_READ || prot == PAGE_EXECUTE_READWRITE || prot == PAGE_EXECUTE_WRITECOPY;
}
bool in_exec_range(std::uintptr_t p) noexcept {
    for (std::size_t i = 0; i < range_count; ++i)
        if (p >= ranges[i].begin && p < ranges[i].end) return true;
    return false;
}

bool executable(std::uint64_t v) noexcept {
    return v && in_exec_range(static_cast<std::uintptr_t>(v)) && executable_page(static_cast<std::uintptr_t>(v));
}
bool is_function_start(std::uintptr_t p) noexcept {
    DWORD64 base = 0;
    auto* info = RtlLookupFunctionEntry(p, &base, nullptr);
    return info && base == image_base && p == base + info->BeginAddress;
}

bool find_image() noexcept {
    wchar_t path[32768]{};
    const auto n = GetModuleFileNameW(nullptr, path, DWORD(std::size(path)));
    if (!n || n >= std::size(path)) return false;
    const auto* basename = std::wcsrchr(path, L'\\');
    basename = basename ? basename + 1 : path;
    if (!host_profile::matches_process(GameTarget::GtaVLegacy, basename)) return false;
    image_base = reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
    IMAGE_DOS_HEADER dos{};
    IMAGE_NT_HEADERS64 nt{};
    if (!read_at(image_base, dos) || dos.e_magic != IMAGE_DOS_SIGNATURE || dos.e_lfanew <= 0 || dos.e_lfanew > 0x100000 ||
        !read_at(image_base + dos.e_lfanew, nt) || nt.Signature != IMAGE_NT_SIGNATURE ||
        nt.FileHeader.Machine != IMAGE_FILE_MACHINE_AMD64 || nt.OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC ||
        nt.FileHeader.NumberOfSections > 96 || !nt.OptionalHeader.SizeOfImage)
        return false;
    image_end = image_base + nt.OptionalHeader.SizeOfImage;
    const auto sections = image_base + dos.e_lfanew + offsetof(IMAGE_NT_HEADERS64, OptionalHeader) + nt.FileHeader.SizeOfOptionalHeader;
    range_count = 0;
    for (unsigned i = 0; i < nt.FileHeader.NumberOfSections; ++i) {
        IMAGE_SECTION_HEADER sh{};
        if (!read_at(sections + i * sizeof(sh), sh)) return false;
        if (!(sh.Characteristics & IMAGE_SCN_MEM_EXECUTE) || !sh.Misc.VirtualSize) continue;
        if (std::uint64_t(sh.VirtualAddress) + sh.Misc.VirtualSize > nt.OptionalHeader.SizeOfImage || range_count == ranges.size())
            return false;
        ranges[range_count++] = {image_base + sh.VirtualAddress, image_base + sh.VirtualAddress + sh.Misc.VirtualSize};
    }
    if (!range_count) return false;

    for (std::size_t i = 0; i < range_count; ++i)
        if (!readable(ranges[i].begin, ranges[i].end)) return false;
    return true;
}

std::uintptr_t find_signature() noexcept {
    std::uintptr_t match = 0;
    for (std::size_t r = 0; r < range_count; ++r) {
        const auto begin = ranges[r].begin, end = ranges[r].end;
        if (end - begin < sig.size()) continue;
        for (auto p = begin; p <= end - sig.size(); ++p) {
            if (*reinterpret_cast<const unsigned char*>(p) != sig[0]) continue;
            bool same = true;
            for (std::size_t i = 1; i < sig.size() && same; ++i)
                same = !fixed[i] || *reinterpret_cast<const unsigned char*>(p + i) == sig[i];
            if (!same) continue;
            if (match) return 0;
            match = p;
        }
    }
    return match;
}

bool resolve_pointers(std::uintptr_t m) noexcept {
    std::int32_t table_disp = 0, call_disp = 0;
    if (!read_at(m + 3, table_disp) || !read_at(m + 12, call_disp)) return false;
    const auto table = m + 7 + static_cast<std::intptr_t>(table_disp);
    const auto getter = m + 16 + static_cast<std::intptr_t>(call_disp);
    if (table < image_base || table + sizeof(void*) > image_end || !readable(table, table + sizeof(void*))) return false;
    if (!executable(getter) || !is_function_start(getter)) return false;
    table_address = table;
    get_handler = reinterpret_cast<GetHandler>(getter);
    return true;
}

std::uint64_t guarded_resolve(std::uint64_t hash) noexcept {
    __try {
        return static_cast<std::uint64_t>(get_handler(reinterpret_cast<void*>(table_address), hash));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        resolver_fault.store(true, std::memory_order_release);
        return 0;
    }
}
void terminal_fault(const char* reason) noexcept {
    retry.fault();
    bridge.publish(reason, 0);
    report(reason);
}

bool attempt() noexcept {
    ProbeReport probe{};
    const auto result = probe_table(&guarded_resolve, &executable, probe);
    if (resolver_fault.load(std::memory_order_acquire)) {
        terminal_fault("Legacy: native lookup faulted; restart required");
        return true;
    }
    char message[256]{};
    const auto now = Retry::Clock::now();
    if (result == Probe::Ready) {
        std::snprintf(message, sizeof(message), "Legacy: native table: total=%zu usable=%zu rejected=%zu shared=%zu",
                      probe.table.total, probe.table.usable, probe.table.rejected, probe.table.shared);
        report(message);
        std::snprintf(message, sizeof(message), "Legacy: bundled reference natives usable: %zu of %zu (informational)",
                      probe.reference_usable, reference_count);
        report(message);
        if (armed.load(std::memory_order_acquire)) {
            bridge.publish("Legacy: native handlers validated; waiting for script context", probe.table.usable);
            table_ready.store(true, std::memory_order_release);
            report("Legacy: handler table validated; natives run only inside the verified script context");
        } else {
            bridge.publish("Legacy: native handler table validated; script context not configured, gameplay off", probe.table.usable);
            report("Legacy: handler table validated; no native has been executed and none will be (no script context)");
        }
        return true;
    }
    if (retry.unresolved_table(now)) {

        if (retry.failures() == 1 || retry.failures() % 30 == 0) {
            std::snprintf(message, sizeof(message),
                          "Legacy: handler validation unresolved (attempt %u): total=%zu usable=%zu rejected=%zu",
                          retry.failures(), probe.table.total, probe.table.usable, probe.table.rejected);
            report(message);
        }
        bridge.publish("Legacy: native handler table not ready; retrying", 0);
        return false;
    }
    terminal_fault("Legacy: handler validation retry limit reached; restart required");
    return true;
}

class ProcessMemory final : public script_hook::Memory {
  public:
    bool read(std::uintptr_t address, void* out, std::size_t size) const noexcept override {
        SIZE_T got = 0;
        return address && ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(address), out, size, &got) &&
               got == size;
    }
};
bool guarded_dispatch(NativeFn fn, ScriptCallContext* ctx) noexcept {
    __try {
        fn(ctx);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}


class Port final : public NativePort {
  public:
    std::uint64_t registered_count() const noexcept override {
        return table_ready.load(std::memory_order_acquire) && !poisoned ? NativeTable::usable_count() : 0;
    }
    bool player_native_available(uint64_t h) const noexcept override { if(!table_ready.load(std::memory_order_acquire)||poisoned)return false;auto i=native_index(h);return i&&NativeTable::usable(*i); }
    std::optional<black_hole::Vec3> black_hole_hit(int handle) noexcept override {
        if(!black_hole_ready())return {};
        int32_t hit=0,entity=0;ScrVector at{},normal{};
        const auto r=NativeInvoker::call<4848,int,true>(handle,&hit,&at,&normal,&entity);
        if(!r&&r.error==native::Error::backend_fault)poisoned=true;
        if(!r||r.value!=2||!hit)return {};
        const black_hole::Vec3 result{at.x,at.y,at.z};
        return black_hole::finite(result)?std::optional<black_hole::Vec3>{result}:std::nullopt;
    }
    auto_drive::Capabilities auto_drive_caps() const noexcept override {
        if(!(table_ready.load(std::memory_order_acquire)&&!poisoned))return {};
        return v_auto_drive::capabilities([](uint64_t h){auto i=native_index(h);return i&&NativeTable::usable(*i);});
    }
    std::optional<auto_drive::Point> auto_drive_node(auto_drive::Point p) noexcept override {
        if(!auto_drive_caps().destination)return {};
        ScrVector at{};float heading=0.f;
        const auto r=NativeInvoker::call<3806,int,true>(p[0],p[1],p[2],&at,&heading,1,3.f,0.f);
        if(!r&&r.error==native::Error::backend_fault)poisoned=true;
        if(!r||!r.value)return {};
        auto_drive::Point result{at.x,at.y,at.z};
        return auto_drive::valid_point(result)?std::optional<auto_drive::Point>{result}:std::nullopt;
    }
    bool black_hole_ready() const noexcept override {
        if(!(table_ready.load(std::memory_order_acquire)&&!poisoned)) return false;
        for(auto h:v_black_hole::required){if(h==v_black_hole::h::explode||h==v_black_hole::h::entity_model||h==v_black_hole::h::static_entity||h==v_black_hole::h::set_health||h==v_black_hole::h::set_engine||h==v_black_hole::h::attached_to||h==v_black_hole::h::ped_vehicle||h==v_black_hole::h::project||h==v_black_hole::h::closest_object||h==v_black_hole::h::last_vehicle||h==v_black_hole::h::vehicle_blip)continue;const auto i=native_index(h);if(!i||!NativeTable::usable(*i))return false;}
        return true;
    }
    std::optional<Cells> invoke(std::uint64_t h, std::initializer_list<std::uint64_t> a, unsigned cells) noexcept override {
        if (poisoned || !table_ready.load(std::memory_order_acquire) || a.size() > 16 || cells < 1 || cells > 3) return {};
        const auto index = native_index(h);
        if (!index) return {};
        std::uint64_t result[10]{};
        const auto error = NativeInvoker::call_cells(*index, std::span<const std::uint64_t>(a.begin(), a.size()), result);
        if (error == native::Error::backend_fault) {
            poisoned = true;
            return {};
        }
        if (error != native::Error::ok) return {};
        return Cells{result[0], result[1], result[2]};
    }
};
void gameplay_fault(const char* reason) noexcept;
class Tls final : public script_hook::TlsAccess {
  public:
    std::uintptr_t block() const noexcept override {
        std::uintptr_t array = static_cast<std::uintptr_t>(__readgsqword(0x58)), tls = 0;
        return ProcessMemory{}.get(array, tls) ? tls : 0;
    }
    bool write_pointer(std::uintptr_t address, std::uintptr_t value) noexcept override {
        __try {
            *reinterpret_cast<volatile std::uintptr_t*>(address) = value;
            return true;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
    }
    bool write_byte(std::uintptr_t address, std::uint8_t value) noexcept override {
        __try {
            *reinterpret_cast<volatile std::uint8_t*>(address) = value;
            return true;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
    }
};

void gameplay_tick() noexcept {
    static const ProcessMemory memory;
    static Tls tls;
    const auto now = Retry::Clock::now();
    if (!tick_retry.due(now)) return;
    const auto thread = script_hook::find_story_thread(memory, thread_array);
    if (!thread) {
        if (!vm_seen.exchange(true)) report("Legacy: main_persistent thread not found yet; waiting");
        tick_retry.defer(now);
        return;
    }
    if (!story_seen.exchange(true)) report("Legacy: first main_persistent script thread adopted");
    const bool ran = script_hook::run_as_script(memory, tls, *thread, [] {
        Port port;
        NativeInvoker::Scope window;
        if (window.active()) bridge.tick(port);
    });
    if (!ran) {
        tick_retry.defer(now);
        return;
    }
    if (NativeInvoker::faulted()) poisoned = true;
    if (poisoned) {
        gameplay_fault("Legacy: native invocation fault or unsupported vector result; restart required");
        return;
    }
    const auto sampled = bridge.snapshot();
    if (!last_sample_status || std::strcmp(last_sample_status, sampled.status) != 0) {
        report(sampled.status);
        last_sample_status = sampled.status;
    }
    if (sampled.player_valid) tick_retry.ready();
    else tick_retry.defer(now);
}

bool run_threads_hook(std::uint32_t ops) {
    if (armed.load(std::memory_order_acquire) && !poisoned && table_ready.load(std::memory_order_acquire) &&
        !callback_busy.test_and_set(std::memory_order_acquire)) {
        if (armed.load(std::memory_order_acquire) && !poisoned) gameplay_tick();
        callback_busy.clear(std::memory_order_release);
    }
    return original_run(ops);
}
void gameplay_fault(const char* reason) noexcept {
    poisoned = true;
    armed = false;
    bridge.stop(reason);
    report(reason);
}
bool executable_start(std::uintptr_t p) noexcept { return executable(p) && is_function_start(p); }
bool in_image(std::uintptr_t p) noexcept { return p >= image_base && p < image_end; }


const char* install_script_hook(Mode mode) noexcept {
    static const ProcessMemory memory;
    std::optional<std::uintptr_t> found;
    for (std::size_t r = 0; r < range_count; ++r) {
        const auto* begin = reinterpret_cast<const std::uint8_t*>(ranges[r].begin);
        const auto* end = reinterpret_cast<const std::uint8_t*>(ranges[r].end);
        if (const auto hit = script_hook::scan_unique(begin, end, executable_start)) {
            if (found) return "Legacy script hook signature is ambiguous; native probe only";
            found = hit;
        }
    }
    if (!found) return "Legacy script hook signature missing or ambiguous; native probe only";
    const auto resolved = script_hook::resolve(memory, *found, in_image);
    if (!resolved || !readable(resolved->thread_array, resolved->thread_array + 16))
        return "Legacy script thread array failed validation; native probe only";
    thread_array = resolved->thread_array;
    NativeInvoker::set_dispatch(&guarded_dispatch);
    const auto mh = MH_Initialize();
    if (mh != MH_OK && mh != MH_ERROR_ALREADY_INITIALIZED) return "Legacy hook initialization failed; native probe only";
    auto* target = reinterpret_cast<void*>(resolved->run_script_threads);
    if (MH_CreateHook(target, reinterpret_cast<void*>(&run_threads_hook), reinterpret_cast<void**>(&original_run)) != MH_OK)
        return "Legacy script hook creation failed; native probe only";
    gameplay_mode = mode;
    bridge.start(true, mode);
    armed = true;
    if (MH_EnableHook(target) != MH_OK) {
        armed = false;
        bridge.start(false, Mode::Off, "Legacy script hook activation failed; native probe only");
        MH_RemoveHook(target);
        return "Legacy script hook activation failed; native probe only";
    }
    vm_target = target;
    return "";
}
void worker() noexcept {
    std::unique_lock lock(shared->mutex);
    if (shared->wake.wait_for(lock, startup_delay, [] { return shared->stop; })) return;
    while (!shared->stop) {
        lock.unlock();
        const bool done = attempt();
        lock.lock();
        if (done) return;
        if (shared->wake.wait_for(lock, Retry::interval, [] { return shared->stop; })) return;
    }
}
}
GamePort& legacy_game_bridge() noexcept { return bridge; }
void initialise_legacy_game_bridge(const char* mode, void (*log)(const char*) noexcept) noexcept {
    std::lock_guard lock(install_mutex);
    logger = log;
    if (installed) return;
    const std::string_view requested = mode ? mode : "off";
    const bool probe = requested == "native-readonly" || requested == "native-player" || requested == "native-vehicle";
    if (!probe) {
        bridge.publish("UI/SDK preview: native probe disabled; configure game_mode.txt to enable", 0);
        report("Legacy: native probe disabled by configuration; no game memory is read");
        return;
    }
    if (!find_image()) {
        bridge.publish("Legacy image validation failed; UI/SDK only", 0);
        report("Legacy: executable validation failed");
        return;
    }
    const auto match = find_signature();
    if (!match) {
        bridge.publish("Legacy signature missing or ambiguous; UI/SDK only", 0);
        report("Legacy: native table signature missing or ambiguous");
        return;
    }
    if (!resolve_pointers(match)) {
        bridge.publish("Legacy table or lookup function failed validation; UI/SDK only", 0);
        report("Legacy: registration table or get_native_handler failed validation");
        return;
    }
    installed = true;
    const char* hook_reason = "Legacy script hook setup failed; native probe only";
    try {
        hook_reason = install_script_hook(parse_mode(requested));
    } catch (...) {
    }
    if (*hook_reason) {
        bridge.publish(hook_reason, 0);
        report(hook_reason);
    } else {
        report("Legacy: script hook installed (external game reference run_script_threads); natives stay off until the table validates");
    }
    bridge.publish(armed.load() ? "Legacy: resolving native handler table; gameplay armed"
                                : "Legacy: resolving native handler table",
                   0);
    report("Legacy: native table signature validated; probing after start-up delay");
    try {
        std::thread(worker).detach();
    } catch (...) {
        installed = false;
        bridge.publish("Legacy probe thread unavailable; UI/SDK only", 0);
        report("Legacy: probe thread could not be started");
    }
}
void stop_legacy_game_bridge() noexcept {
    armed = false;
    bridge.stop();
    {
        std::lock_guard lock(shared->mutex);
        shared->stop = true;
    }
    shared->wake.notify_all();

}
}
