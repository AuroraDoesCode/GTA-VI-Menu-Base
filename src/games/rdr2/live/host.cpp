#include "games/rdr2/live/host.hpp"
#ifndef _WIN32
namespace aurora {
bool start_rdr2_live_provider(void (*)(const char*) noexcept) noexcept { return false; }
void stop_rdr2_live_provider() noexcept {}
}
#else
#include "games/rdr2/entry.hpp"
#include "games/rdr2/live/driver.hpp"
#include "games/rdr2/live/locate.hpp"
#include "games/rdr2/native_gameplay_adapter.hpp"
#include <MinHook.h>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <mutex>
#include <optional>
#include <vector>
#include <windows.h>
#include <intrin.h>

namespace aurora {
namespace {
using namespace rdr2::live;
using Clock = std::chrono::steady_clock;

class ProcessMemory final : public Memory {
  public:
    bool read(std::uintptr_t address, void* out, std::size_t size) const noexcept override {
        SIZE_T got = 0;
        return address && ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(address), out, size, &got) && got == size;
    }
};

struct State {
    std::atomic<bool> enabled{false};
    bool installed = false;
    std::atomic<bool> reset_pending{false};
    std::mutex mutex;
    Located located{};
    ProcessMemory memory;
    void (*log)(const char*) noexcept = nullptr;
    bool (*original)(void*, int) = nullptr;
    std::optional<Driver> driver;
} g;

void note(const char* text) noexcept { if (g.log) g.log(text); }

void note_minhook_failure(const char* operation, MH_STATUS status) noexcept {
    char text[256];
    const char* name = MH_StatusToString(status);
    std::snprintf(text, sizeof(text), "RDR2 live provider: %s failed: %s (%d); provider off",
                  operation, name ? name : "unknown MinHook status", static_cast<int>(status));
    note(text);
}

rdr2::Session probe() noexcept { return story_signal(g.memory, g.located); }



class ScriptScope {
    std::uintptr_t* current_ = nullptr;
    std::uintptr_t previous_ = 0;
    std::uint8_t* running_ = nullptr;
    std::uint8_t previous_running_ = 0;
    bool active_ = false;

  public:
    explicit ScriptScope(std::uintptr_t thread) noexcept {
        std::uintptr_t prev = 0;
        if (!thread || !g.memory.get(g.located.current_thread, prev)) return;
        const auto tls = *reinterpret_cast<std::uintptr_t*>(__readgsqword(0x58));
        std::uint8_t flag = 0;
        if (!tls || !g.memory.get(tls + tls_running_script_offset, flag)) return;
        current_ = reinterpret_cast<std::uintptr_t*>(g.located.current_thread);
        running_ = reinterpret_cast<std::uint8_t*>(tls + tls_running_script_offset);
        previous_ = prev;
        previous_running_ = flag;
        *current_ = thread;
        *running_ = 1;
        active_ = true;
    }
    ~ScriptScope() {
        if (!active_) return;
        *running_ = previous_running_;
        *current_ = previous_;
    }
    ScriptScope(const ScriptScope&) = delete;
    ScriptScope& operator=(const ScriptScope&) = delete;
    bool active() const noexcept { return active_; }
};

void frame() noexcept {
    if (g.reset_pending.exchange(false)) g.driver->restart();
    g.driver->frame(Clock::now(), [](std::uintptr_t thread, auto&& body) {
        ScriptScope scope(thread);
        if (!scope.active()) return false;
#if defined(_MSC_VER)
        static const bool guarded = (rdr2::typed::NativeInvoker::set_dispatch(&rdr2::typed::guarded_dispatch), true);
        (void)guarded;
#endif
        body();
        return true;
    });
}

bool detour(void* threads, int unk) {
    if (g.enabled.load(std::memory_order_acquire)) frame();
    return g.original(threads, unk);
}


bool describe_image(std::uintptr_t& base, std::size_t& size, std::vector<Range>& code, std::vector<Range>& data) noexcept {
    try {
        const auto* mz = reinterpret_cast<const IMAGE_DOS_HEADER*>(GetModuleHandleW(nullptr));
        if (!mz || mz->e_magic != IMAGE_DOS_SIGNATURE) return false;
        const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(reinterpret_cast<const std::uint8_t*>(mz) + mz->e_lfanew);
        if (nt->Signature != IMAGE_NT_SIGNATURE || nt->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC) return false;
        base = reinterpret_cast<std::uintptr_t>(mz);
        size = nt->OptionalHeader.SizeOfImage;
        const auto* sec = IMAGE_FIRST_SECTION(nt);
        for (unsigned i = 0; i < nt->FileHeader.NumberOfSections; ++i) {
            const auto& s = sec[i];
            const Range r{s.VirtualAddress, s.Misc.VirtualSize};
            if (!r.size || static_cast<std::uint64_t>(r.rva) + r.size > size) continue;
            if (s.Characteristics & IMAGE_SCN_MEM_EXECUTE) code.push_back(r);
            else if ((s.Characteristics & IMAGE_SCN_MEM_READ) && (s.Characteristics & IMAGE_SCN_MEM_WRITE)) data.push_back(r);
        }
        return !code.empty() && !data.empty();
    } catch (...) { return false; }
}

#if defined(_MSC_VER)
Missing locate_guarded(const Image& im, Located& out) noexcept {
    __try { return locate(im, out); } __except (EXCEPTION_EXECUTE_HANDLER) { return Missing::GetNativeHandler; }
}
#else
Missing locate_guarded(const Image& im, Located& out) noexcept { return locate(im, out); }
#endif
}

bool start_rdr2_live_provider(void (*log)(const char*) noexcept) noexcept {
    std::lock_guard lock(g.mutex);
    g.log = log;
    if (g.installed) { g.reset_pending.store(true); g.enabled.store(true); return true; }
    std::uintptr_t base = 0;
    std::size_t size = 0;
    std::vector<Range> code, data;
    if (!describe_image(base, size, code, data)) { note("RDR2 live provider: could not read the main module's sections; off"); return false; }
    const Image im{{reinterpret_cast<const std::uint8_t*>(base), size}, base, code, data};
    Located l{};
    if (const auto miss = locate_guarded(im, l); miss != Missing::None) {
        char text[160];
        std::snprintf(text, sizeof(text), "RDR2 live provider: signature not usable - %s; off", missing_name(miss));
        note(text);
        return false;
    }
    g.located = l;
    g.driver.emplace(g.memory, g.located,
                     rdr2::typed::Resolver{reinterpret_cast<rdr2::typed::GetNativeHandlerFn>(l.get_native_handler),
                                              reinterpret_cast<rdr2::typed::FixVectorsFn>(l.fix_vectors)},
                     &probe, log);
    const auto st = MH_Initialize();
    if (st != MH_OK && st != MH_ERROR_ALREADY_INITIALIZED) {
        note_minhook_failure("MH_Initialize", st);
        return false;
    }
    HMODULE pinned{};
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                            reinterpret_cast<LPCWSTR>(&detour), &pinned)) { note("RDR2 live provider: could not pin module; off"); return false; }
    void* target = reinterpret_cast<void*>(l.run_script_threads);
    const auto created = MH_CreateHook(target, reinterpret_cast<void*>(&detour), reinterpret_cast<void**>(&g.original));
    if (created != MH_OK) {

        note_minhook_failure("MH_CreateHook", created);
        return false;
    }
    note("RDR2 live provider: MH_CreateHook succeeded");
    const auto activated = MH_EnableHook(target);
    if (activated != MH_OK) {
        note_minhook_failure("MH_EnableHook", activated);
        const auto removed = MH_RemoveHook(target);
        if (removed != MH_OK) note_minhook_failure("MH_RemoveHook (startup cleanup)", removed);
        return false;
    }
    g.installed = true;
    g.enabled.store(true, std::memory_order_release);
    note("RDR2 live provider: script-thread hook installed; waiting for the engine to register natives");
    return true;
}



void stop_rdr2_live_provider() noexcept { g.enabled.store(false, std::memory_order_release); }
}
#endif
