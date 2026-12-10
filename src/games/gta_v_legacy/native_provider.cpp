#include "games/gta_v_legacy/entry.hpp"
#include "games/gta_v_legacy/backend.hpp"
#include "games/gta_v_legacy/native_port.hpp"
#include "games/gta_v_legacy/script_context.hpp"
#include "games/gta_v_legacy/retry.hpp"
#include "games/gta_v_legacy/table_probe.hpp"
#include "host_profile.hpp"
#include <Windows.h>
#include <MinHook.h>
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

// GTA V Legacy native provider.
// The provider resolves the complete Legacy crossmap first, then dispatches only the explicit 39-native
// application allowlist from a validated main_persistent ScriptVM callback. UI/Lua threads never invoke natives.
namespace aurora {
namespace {
using namespace legacy;
Backend bridge;

// GTA V script VM pointer discovery follows the YimMenu legacy ScriptVM/current-script-thread pointer pattern.
// Pattern: two RIP-relative stores followed by `mov rax, [rcx+rdi*8]`.
// The ScriptVM call target is read from the RIP-relative call operand at +0x28.
constexpr std::array<unsigned char, 18> vm_sig{
    0x48, 0x89, 0x2D, 0, 0, 0, 0,
    0x48, 0x89, 0x2D, 0, 0, 0, 0,
    0x48, 0x8B, 0x04, 0xF9};
constexpr std::array<bool, 18> vm_fixed{
    true, true, true, false, false, false, false,
    true, true, true, false, false, false, false,
    true, true, true, true};

// Native table signature from the Legacy invoker reference (`NH`).
constexpr std::array<unsigned char, 21> table_sig{
    0x48, 0x8D, 0x0D, 0, 0, 0, 0, 0x48, 0x8B, 0x14, 0xFA,
    0xE8, 0, 0, 0, 0, 0x48, 0x85, 0xC0, 0x75, 0x0A};
constexpr std::array<bool, 21> table_fixed{
    true, true, true, false, false, false, false, true, true, true, true,
    true, false, false, false, false, true, true, true, true, true};

constexpr auto startup_delay = std::chrono::seconds(15);
using GetHandler = std::uintptr_t (*)(void* table, std::uint64_t hash);
using VmFn = int (*)(std::uint64_t* stack, std::uint64_t** globals, void* program, void* context);
struct Range { std::uintptr_t begin = 0, end = 0; };
struct Shared { std::mutex mutex; std::condition_variable wake; bool stop = false; };
Shared* shared = new Shared; // Detached worker state intentionally outlives static teardown.
std::mutex install_mutex;
bool install_attempted = false;
void (*logger)(const char*) noexcept = nullptr;
std::array<Range, 16> ranges{};
std::size_t range_count = 0;
std::uintptr_t image_base = 0, image_end = 0, table_address = 0;
std::uintptr_t current_thread_slot = 0;
GetHandler get_handler = nullptr;
VmFn original_vm = nullptr;
void* vm_target = nullptr;
std::atomic_bool running{false}, cached{false}, poisoned{false}, vm_seen{false}, story_seen{false};
std::atomic_flag callback_busy = ATOMIC_FLAG_INIT;
Retry retry;
Mode selected_mode = Mode::Off;
const char* last_sample_status = nullptr;

void report(const char* message) noexcept { if (logger) logger(message); }

template <class T> bool read_at(std::uintptr_t address, T& value) noexcept {
    SIZE_T got = 0;
    return address && ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(address),
                                        &value, sizeof(value), &got) && got == sizeof(value);
}
bool readable_protect(DWORD protection) noexcept {
    if (protection & (PAGE_GUARD | PAGE_NOACCESS)) return false;
    switch (protection & 0xff) {
    case PAGE_READONLY: case PAGE_READWRITE: case PAGE_WRITECOPY:
    case PAGE_EXECUTE_READ: case PAGE_EXECUTE_READWRITE: case PAGE_EXECUTE_WRITECOPY: return true;
    default: return false;
    }
}
bool readable(std::uintptr_t begin, std::uintptr_t end) noexcept {
    if (!begin || end <= begin) return false;
    for (auto address = begin; address < end;) {
        MEMORY_BASIC_INFORMATION memory{};
        if (VirtualQuery(reinterpret_cast<void*>(address), &memory, sizeof(memory)) != sizeof(memory) ||
            memory.State != MEM_COMMIT || !readable_protect(memory.Protect)) return false;
        const auto next = reinterpret_cast<std::uintptr_t>(memory.BaseAddress) + memory.RegionSize;
        if (next <= address) return false;
        address = next;
    }
    return true;
}
bool executable_page(std::uintptr_t address) noexcept {
    MEMORY_BASIC_INFORMATION memory{};
    if (VirtualQuery(reinterpret_cast<void*>(address), &memory, sizeof(memory)) != sizeof(memory) ||
        memory.State != MEM_COMMIT || (memory.Protect & PAGE_GUARD)) return false;
    const auto protection = memory.Protect & 0xff;
    return protection == PAGE_EXECUTE || protection == PAGE_EXECUTE_READ ||
           protection == PAGE_EXECUTE_READWRITE || protection == PAGE_EXECUTE_WRITECOPY;
}
bool in_exec_range(std::uintptr_t address) noexcept {
    for (std::size_t i = 0; i < range_count; ++i)
        if (address >= ranges[i].begin && address < ranges[i].end) return true;
    return false;
}
bool executable(std::uint64_t address) noexcept {
    const auto pointer = static_cast<std::uintptr_t>(address);
    return pointer && in_exec_range(pointer) && executable_page(pointer);
}
bool is_function_start(std::uintptr_t address) noexcept {
    DWORD64 base = 0;
    auto* unwind = RtlLookupFunctionEntry(address, &base, nullptr);
    return unwind && base == image_base && address == base + unwind->BeginAddress;
}

// Validates GTA5.exe PE headers and records executable image sections before scanning.
bool find_image() noexcept {
    wchar_t path[32768]{};
    const auto length = GetModuleFileNameW(nullptr, path, DWORD(std::size(path)));
    if (!length || length >= std::size(path)) return false;
    const auto* basename = std::wcsrchr(path, L'\\');
    basename = basename ? basename + 1 : path;
    if (!host_profile::matches_process(GameTarget::GtaVLegacy, basename)) return false;

    image_base = reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
    IMAGE_DOS_HEADER dos{};
    IMAGE_NT_HEADERS64 nt{};
    if (!read_at(image_base, dos) || dos.e_magic != IMAGE_DOS_SIGNATURE || dos.e_lfanew <= 0 ||
        dos.e_lfanew > 0x100000 || !read_at(image_base + dos.e_lfanew, nt) ||
        nt.Signature != IMAGE_NT_SIGNATURE || nt.FileHeader.Machine != IMAGE_FILE_MACHINE_AMD64 ||
        nt.OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC || nt.FileHeader.NumberOfSections > 96 ||
        !nt.OptionalHeader.SizeOfImage) return false;

    image_end = image_base + nt.OptionalHeader.SizeOfImage;
    const auto section_table = image_base + dos.e_lfanew + offsetof(IMAGE_NT_HEADERS64, OptionalHeader) +
                               nt.FileHeader.SizeOfOptionalHeader;
    range_count = 0;
    for (unsigned i = 0; i < nt.FileHeader.NumberOfSections; ++i) {
        IMAGE_SECTION_HEADER section{};
        if (!read_at(section_table + i * sizeof(section), section)) return false;
        if (!(section.Characteristics & IMAGE_SCN_MEM_EXECUTE) || !section.Misc.VirtualSize) continue;
        if (std::uint64_t(section.VirtualAddress) + section.Misc.VirtualSize > nt.OptionalHeader.SizeOfImage ||
            range_count == ranges.size()) return false;
        ranges[range_count++] = {image_base + section.VirtualAddress,
                                 image_base + section.VirtualAddress + section.Misc.VirtualSize};
    }
    if (!range_count) return false;
    for (std::size_t i = 0; i < range_count; ++i)
        if (!readable(ranges[i].begin, ranges[i].end)) return false;
    return true;
}

template <std::size_t N>
std::uintptr_t find_unique(const std::array<unsigned char, N>& signature,
                           const std::array<bool, N>& fixed, std::size_t tail_bytes = 0) noexcept {
    std::uintptr_t match = 0;
    for (std::size_t range = 0; range < range_count; ++range) {
        const auto begin = ranges[range].begin;
        const auto end = ranges[range].end;
        if (end - begin < signature.size() + tail_bytes) continue;
        for (auto address = begin; address <= end - signature.size() - tail_bytes; ++address) {
            if (*reinterpret_cast<const unsigned char*>(address) != signature[0]) continue;
            bool equal = true;
            for (std::size_t i = 1; i < signature.size() && equal; ++i)
                equal = !fixed[i] || *reinterpret_cast<const unsigned char*>(address + i) == signature[i];
            if (!equal) continue;
            if (match) return 0; // Ambiguous signatures fail closed.
            match = address;
        }
    }
    return match;
}

bool resolve_native_table() noexcept {
    const auto match = find_unique(table_sig, table_fixed);
    if (!match) return false;
    std::int32_t table_displacement = 0, getter_displacement = 0;
    if (!read_at(match + 3, table_displacement) || !read_at(match + 12, getter_displacement)) return false;
    const auto table = match + 7 + static_cast<std::intptr_t>(table_displacement);
    const auto getter = match + 16 + static_cast<std::intptr_t>(getter_displacement);
    if (table < image_base || table + sizeof(void*) > image_end || !readable(table, table + sizeof(void*)) ||
        !executable(getter) || !is_function_start(getter)) return false;
    table_address = table;
    get_handler = reinterpret_cast<GetHandler>(getter);
    return true;
}

bool resolve_script_vm() noexcept {
    const auto match = find_unique(vm_sig, vm_fixed, 0x30);
    if (!match) return false;
    std::int32_t thread_displacement = 0, vm_displacement = 0;
    unsigned char call_opcode = 0;
    if (!read_at(match + 3, thread_displacement) || !read_at(match + 0x28, vm_displacement) ||
        !read_at(match + 0x27, call_opcode) || call_opcode != 0xE8) return false;
    const auto thread_slot = match + 7 + static_cast<std::intptr_t>(thread_displacement);
    const auto script_vm = match + 0x2C + static_cast<std::intptr_t>(vm_displacement);
    if (thread_slot < image_base || thread_slot + sizeof(void*) > image_end ||
        !readable(thread_slot, thread_slot + sizeof(void*)) || !executable(script_vm) ||
        !is_function_start(script_vm)) return false;
    current_thread_slot = thread_slot;
    vm_target = reinterpret_cast<void*>(script_vm);
    return true;
}

// Leaf SEH guards around game-owned functions. A fault poisons this provider for the process lifetime.
std::uint64_t guarded_resolve(std::uint64_t hash) noexcept {
    __try {
        return static_cast<std::uint64_t>(get_handler(reinterpret_cast<void*>(table_address), hash));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        poisoned.store(true, std::memory_order_release);
        return 0;
    }
}
bool guarded_dispatch(NativeFn function, ScriptCallContext* context) noexcept {
    __try { function(context); return true; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}

class LegacyPort final : public NativePort {
  public:
    LegacyPort() noexcept : NativePort(poisoned) {}
};

// The current-thread global and VM callback's context pointer must agree. Legacy stores the
// thread id and script hash in its inline scrThreadContext (+0x08), unlike the newer Enhanced
// layout. The program and thread-context hashes must both identify main_persistent.
bool story_context(void* program, void* context) noexcept {
    const auto program_address = reinterpret_cast<std::uintptr_t>(program);
    const auto context_address = reinterpret_cast<std::uintptr_t>(context);
    std::uintptr_t thread = 0;
    if (!read_at(current_thread_slot, thread)) return false;
    return is_main_persistent_context(program_address, context_address, thread,
        [](std::uintptr_t address, std::uint32_t& value) noexcept {
            return read_at(address, value);
        });
}

void terminal_fault(const char* reason) noexcept {
    poisoned.store(true, std::memory_order_release);
    retry.fault();
    bridge.stop(reason);
    report(reason);
}

// Resolves the full generated crossmap on a background thread. It does not execute native handlers.
bool attempt_table() noexcept {
    ProbeReport probe{};
    const auto result = probe_table(&guarded_resolve, &executable, probe);
    if (poisoned.load(std::memory_order_acquire)) {
        terminal_fault("Legacy: native lookup faulted; restart required");
        return true;
    }
    char message[256]{};
    const auto now = Retry::Clock::now();
    if (result == Probe::Ready) {
        std::snprintf(message, sizeof(message),
                      "Legacy: native table: total=%zu usable=%zu rejected=%zu shared=%zu",
                      probe.table.total, probe.table.usable, probe.table.rejected, probe.table.shared);
        report(message);
        // Publish diagnostics before making the cache visible to the VM hook. This avoids a race where
        // the first callback samples successfully and a late diagnostic publish then erases that sample.
        bridge.publish("Legacy: native table validated; waiting for main_persistent script context", probe.table.usable);
        cached.store(true, std::memory_order_release);
        report("Legacy: allowlisted handlers ready; dispatch is restricted to the ScriptVM callback");
        return true;
    }
    if (retry.unresolved_table(now)) {
        if (retry.failures() == 1 || retry.failures() % 30 == 0) {
            std::snprintf(message, sizeof(message),
                          "Legacy: handler validation unresolved (attempt %u): total=%zu valid_unique=%zu non_executable=%zu duplicate=%zu",
                          retry.failures(), allowed_count, probe.validation.unique, probe.validation.invalid,
                          probe.validation.duplicate);
            report(message);
        }
        bridge.publish("Legacy: handler table not ready; retrying", 0);
        return false;
    }
    terminal_fault("Legacy: handler validation retry limit reached; restart required");
    return true;
}

void worker() noexcept {
    std::unique_lock lock(shared->mutex);
    if (shared->wake.wait_for(lock, startup_delay, [] { return shared->stop; })) return;
    while (!shared->stop) {
        lock.unlock();
        const bool done = attempt_table();
        lock.lock();
        if (done || shared->wake.wait_for(lock, Retry::interval, [] { return shared->stop; })) return;
    }
}

int vm_hook(std::uint64_t* stack, std::uint64_t** globals, void* program, void* context) {
    if (running.load(std::memory_order_acquire) && cached.load(std::memory_order_acquire) &&
        !poisoned.load(std::memory_order_acquire)) {
        if (!vm_seen.exchange(true, std::memory_order_acq_rel))
            report("Legacy: first ScriptVM callback observed; waiting for validated story-script context");
        if (story_context(program, context) && !callback_busy.test_and_set(std::memory_order_acquire)) {
            if (running.load(std::memory_order_acquire) && cached.load(std::memory_order_acquire) &&
                !poisoned.load(std::memory_order_acquire)) {
                if (!story_seen.exchange(true, std::memory_order_acq_rel))
                    report("Legacy: validated main_persistent ScriptVM context");
                LegacyPort port;
                {
                    NativeInvoker::Scope call_window;
                    if (call_window.active()) bridge.tick(port);
                }
                if (NativeInvoker::faulted() || poisoned.load(std::memory_order_acquire)) {
                    terminal_fault("Legacy: native invocation fault; restart required");
                } else {
                    const auto snapshot = bridge.snapshot();
                    if (!last_sample_status || std::strcmp(last_sample_status, snapshot.status) != 0) {
                        report(snapshot.status);
                        last_sample_status = snapshot.status;
                    }
                }
            }
            callback_busy.clear(std::memory_order_release);
        }
    }
    return original_vm(stack, globals, program, context);
}
} // namespace

GamePort& legacy_game_bridge() noexcept { return bridge; }

void initialise_legacy_game_bridge(const char* mode, void (*log)(const char*) noexcept) noexcept {
    std::lock_guard lock(install_mutex);
    logger = log;
    if (install_attempted || vm_target || running.load(std::memory_order_acquire) || poisoned.load(std::memory_order_acquire))
        return;

    selected_mode = parse_mode(mode ? mode : "off");
    if (selected_mode == Mode::Off) {
        bridge.start(false, selected_mode,
                     "Legacy disabled; set explicit offline game_mode.txt to enable native execution");
        report("Legacy: disabled by configuration; no game memory is read");
        install_attempted = true;
        return;
    }

    if (!find_image()) {
        bridge.start(false, selected_mode, "Legacy image validation failed; UI/SDK only");
        report("Legacy: executable validation failed");
        install_attempted = true;
        return;
    }
    if (!resolve_native_table()) {
        bridge.start(false, selected_mode, "Legacy native table signature missing or ambiguous; UI/SDK only");
        report("Legacy: native table signature missing, ambiguous or invalid");
        install_attempted = true;
        return;
    }
    if (!resolve_script_vm()) {
        bridge.start(false, selected_mode, "Legacy ScriptVM signature missing or ambiguous; UI/SDK only");
        report("Legacy: current-script-thread / ScriptVM signature missing, ambiguous or invalid");
        install_attempted = true;
        return;
    }

    NativeInvoker::set_dispatch(&guarded_dispatch);
    const auto hook_status = MH_Initialize();
    if (hook_status != MH_OK && hook_status != MH_ERROR_ALREADY_INITIALIZED) {
        bridge.start(false, selected_mode, "Legacy MinHook initialisation failed; UI/SDK only");
        report("Legacy: MinHook initialisation failed");
        install_attempted = true;
        return;
    }
    if (MH_CreateHook(vm_target, reinterpret_cast<void*>(&vm_hook), reinterpret_cast<void**>(&original_vm)) != MH_OK ||
        !original_vm) {
        bridge.start(false, selected_mode, "Legacy ScriptVM hook creation failed; UI/SDK only");
        report("Legacy: ScriptVM hook creation failed");
        install_attempted = true;
        return;
    }

    bridge.start(true, selected_mode, "Legacy: ScriptVM hooked; resolving native handlers");
    running.store(true, std::memory_order_release);
    if (MH_EnableHook(vm_target) != MH_OK) {
        running.store(false, std::memory_order_release);
        bridge.start(false, selected_mode, "Legacy ScriptVM hook activation failed; UI/SDK only");
        report("Legacy: ScriptVM hook activation failed");
        MH_RemoveHook(vm_target);
        install_attempted = true;
        return;
    }

    install_attempted = true;
    report("Legacy: ScriptVM callback installed; waiting for the native handler table");
    try {
        std::thread(worker).detach();
    } catch (...) {
        running.store(false, std::memory_order_release);
        bridge.stop("Legacy probe worker unavailable; restart required");
        report("Legacy: native table worker could not be started");
    }
}

void stop_legacy_game_bridge() noexcept {
    running.store(false, std::memory_order_release);
    bridge.stop();
    {
        std::lock_guard lock(shared->mutex);
        shared->stop = true;
    }
    shared->wake.notify_all();
    // Keep the detour/trampoline resident until process exit. Do not unload the DLL in-process.
}
} // namespace aurora
