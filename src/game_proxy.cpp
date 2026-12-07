// Optional local DXGI host; experimental game API is independent of rendering.
#include "dashboard.hpp"
#include "game_bridge.hpp"
#include <imgui_impl_win32.h>
#include <dxgi1_4.h>
#include <atomic>
#include <cstdint>
#include <algorithm>
#include <exception>
#include <mutex>
#include <map>
#include <memory>
#include <filesystem>
#include <cwchar>
#include <cstdio>
#include <string>
#include <fstream>
#include <vector>
#include <objbase.h>
#if defined(_MSC_VER) && defined(_DLL)
#error AuroraVI game host must use the static MSVC runtime (/MT or /MTd).
#endif
using Microsoft::WRL::ComPtr;
namespace {
HMODULE self_module{};
HMODULE real_module() {
    static HMODULE module = []() -> HMODULE {
        wchar_t path[MAX_PATH]{};
        const UINT n = GetSystemDirectoryW(path, MAX_PATH);
        if (!n || n >= MAX_PATH - 10)
            return nullptr;
        std::wstring full(path, n);
        full += L"\\dxgi.dll";
        HMODULE m = LoadLibraryExW(full.c_str(), nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        return m == self_module ? nullptr : m;
    }();
    return module;
}
std::filesystem::path module_dir(HMODULE mod) {
    std::vector<wchar_t> b(32768);
    auto n = GetModuleFileNameW(mod, b.data(), static_cast<DWORD>(b.size()));
    return n && n < b.size() ? std::filesystem::path(std::wstring(b.data(), n)).parent_path()
                             : std::filesystem::path{};
}
bool enabled() {
    static const bool yes = [] {
        wchar_t path[32768]{};
        auto n = GetModuleFileNameW(nullptr, path, 32768);
        if (!n || n >= 32768)
            return false;
        auto file = std::filesystem::path(path).filename().wstring();
        return _wcsicmp(file.c_str(), L"darner.exe") == 0;
    }();
    return yes;
}
void log(const char* msg) noexcept {
    try {
        auto root = module_dir(self_module) / L"AuroraVI";
        std::filesystem::create_directories(root);
        std::ofstream f(root / L"aurora_graphics.log", std::ios::app);
        f << "[pid=" << GetCurrentProcessId() << " tid=" << GetCurrentThreadId() << "] " << msg << '\n';
    } catch (...) {
    }
}
// Read once per process; change the file before launching the game.
enum class Mode { Forward, Observe, PresentTest, Capture, Attach, Label, Menu, Overlay };
Mode mode() noexcept {
    static const Mode value = []() noexcept {
        try {
            std::ifstream f(module_dir(self_module) / L"AuroraVI" / L"graphics_mode.txt");
            std::string text;
            f >> text;
            if (text == "forward")
                return Mode::Forward;
            if (text == "observe")
                return Mode::Observe;
            if (text == "present")
                return Mode::PresentTest;
            if (text == "capture")
                return Mode::Capture;
            if (text == "attach")
                return Mode::Attach;
            if (text == "label")
                return Mode::Label;
            if (text == "menu")
                return Mode::Menu;
            if (text == "overlay")
                return Mode::Overlay;
        } catch (...) {
        }
        return Mode::PresentTest;
    }();
    return value;
}
const char* mode_name(Mode m) noexcept {
    switch (m) {
    case Mode::Forward:
        return "forward";
    case Mode::Observe:
        return "observe";
    case Mode::PresentTest:
        return "present";
    case Mode::Capture:
        return "capture";
    case Mode::Attach:
        return "attach";
    case Mode::Label:
        return "label";
    case Mode::Menu:
        return "menu";
    case Mode::Overlay:
        return "overlay";
    }
    return "unknown";
}
void log_hr(const char* stage, HRESULT hr) noexcept {
    char b[160]{};
    std::snprintf(b, sizeof(b), "%s returned 0x%08lX", stage, static_cast<unsigned long>(hr));
    log(b);
}
// GetWindowTextW may synchronously message an in-process window owner.
// Never wait for that owner from Present or while holding the graphics lock.
std::atomic<HWND> title_candidate{nullptr}, title_confirmed{nullptr};
DWORD WINAPI title_probe(void*) noexcept {
    for (;;) {
        HWND hwnd = title_candidate.load();
        DWORD pid = 0;
        if (hwnd && IsWindow(hwnd) && IsWindowVisible(hwnd) && !IsIconic(hwnd)) {
            GetWindowThreadProcessId(hwnd, &pid);
            if (pid == GetCurrentProcessId()) {
                wchar_t title[256]{};
                if (GetWindowTextW(hwnd, title, 256) > 0 && _wcsicmp(title, L"Americas") == 0 &&
                    title_candidate.load() == hwnd) {
                    title_confirmed.store(hwnd);
                    log("Americas title confirmed by independent window probe");
                    if (mode() == Mode::Overlay) {
                        try {
                            std::ifstream f(module_dir(self_module) / L"AuroraVI" / L"game_mode.txt");
                            std::string requested = "off";
                            if (f >> requested)
                                aurora::initialise_game_bridge(requested.c_str(), log);
                        } catch (...) {
                            log("Game API configuration failed; graphics unaffected");
                        }
                    }
                    return 0;
                }
            }
        }
        Sleep(250);
    }
}
bool americas_ready(HWND hwnd) noexcept {
    if (!hwnd || !IsWindow(hwnd) || !IsWindowVisible(hwnd) || IsIconic(hwnd))
        return false;
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (pid != GetCurrentProcessId())
        return false;
    // Called under the graphics lock, but no synchronous window message or wait.
    if (title_confirmed.load() == hwnd)
        return true;
    if (title_confirmed.load() != nullptr)
        return false; // no migration in this revision
    title_candidate.store(hwnd);
    static bool started = false;
    if (!started) {
        // The worker is process-lifetime and never holds the graphics lock.
        HMODULE pinned{};
        if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                                reinterpret_cast<LPCWSTR>(&self_module), &pinned))
            return false;
        HANDLE thread = CreateThread(nullptr, 0, title_probe, nullptr, 0, nullptr);
        if (thread) {
            CloseHandle(thread);
            started = true;
            log("Independent Americas title probe started; Present does not wait");
        }
    }
    return false;
}
// As in the reference, capture only the outermost successful creation call.
thread_local bool in_create = false;
struct CreateGuard {
    bool nested = in_create;
    CreateGuard() {
        in_create = true;
    }
    ~CreateGuard() {
        in_create = nested;
    }
};
// Preserve recursive locking semantics: register_chain() calls patch() while
// already holding this lock. Use the Windows primitive directly, rather than
// the MSVC standard-library mutex ABI (which changed between toolsets).
class NativeRecursiveMutex {
    CRITICAL_SECTION section_{};

  public:
    NativeRecursiveMutex() {
        InitializeCriticalSection(&section_);
    }
    ~NativeRecursiveMutex() {
        DeleteCriticalSection(&section_);
    }
    NativeRecursiveMutex(const NativeRecursiveMutex&) = delete;
    NativeRecursiveMutex& operator=(const NativeRecursiveMutex&) = delete;
    void lock() noexcept {
        EnterCriticalSection(&section_);
    }
    void unlock() noexcept {
        LeaveCriticalSection(&section_);
    }
};
// Leaked intentionally: no GPU or Lua cleanup under the loader lock on process exit.
struct State {
    NativeRecursiveMutex lock;
    std::map<std::pair<void**, size_t>, void*> originals;
    struct Chain {
        ComPtr<ID3D12CommandQueue> queue;
        HWND window{};
        std::uint64_t generation{};
    };
    std::map<void*, Chain> chains;
    std::uint64_t active = 0, next_generation = 0;
    HWND window = nullptr;
    DXGI_FORMAT format = DXGI_FORMAT_UNKNOWN;
    std::unique_ptr<aurora::Dx12> gfx;
    std::unique_ptr<aurora::Scripts> scripts;
    std::unique_ptr<aurora::Dashboard> ui;
    bool failed = false;
    DWORD owner = 0;
};
State& st() {
    static auto* s = new State;
    return *s;
}
void** table(void* p) {
    return *reinterpret_cast<void***>(p);
}
template <class T> T original(void* p, size_t slot) {
    auto& s = st();
    std::lock_guard g(s.lock);
    auto i = s.originals.find({table(p), slot});
    return i == s.originals.end() ? nullptr : reinterpret_cast<T>(i->second);
}
void patch(void* p, size_t slot, void* replacement) {
    auto& s = st();
    std::lock_guard g(s.lock);
    auto t = table(p);
    if (!t || !t[slot] || t[slot] == replacement || s.originals.contains({t, slot}))
        return;
    DWORD old = 0;
    if (!VirtualProtect(t + slot, sizeof(void*), PAGE_READWRITE, &old))
        return;
    s.originals[{t, slot}] = t[slot];
    InterlockedExchangePointer(reinterpret_cast<PVOID volatile*>(t + slot), replacement);
    DWORD ignored;
    VirtualProtect(t + slot, sizeof(void*), old, &ignored);
}
using Present = HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain*, UINT, UINT);
using Present1 = HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain1*, UINT, UINT, const DXGI_PRESENT_PARAMETERS*);
using Create = HRESULT(STDMETHODCALLTYPE*)(IDXGIFactory*, IUnknown*, DXGI_SWAP_CHAIN_DESC*, IDXGISwapChain**);
using CreateHwnd = HRESULT(STDMETHODCALLTYPE*)(IDXGIFactory2*, IUnknown*, HWND, const DXGI_SWAP_CHAIN_DESC1*,
                                               const DXGI_SWAP_CHAIN_FULLSCREEN_DESC*, IDXGIOutput*,
                                               IDXGISwapChain1**);
using CreateCore = HRESULT(STDMETHODCALLTYPE*)(IDXGIFactory2*, IUnknown*, IUnknown*,
                                               const DXGI_SWAP_CHAIN_DESC1*, IDXGIOutput*, IDXGISwapChain1**);
using CreateComposition = HRESULT(STDMETHODCALLTYPE*)(IDXGIFactory2*, IUnknown*, const DXGI_SWAP_CHAIN_DESC1*,
                                                      IDXGIOutput*, IDXGISwapChain1**);
// One owner and one selected HWND. A nonmatching swapchain is forwarded untouched.
void overlay(void* key, IDXGISwapChain* base, UINT flags) noexcept {
    if (flags & (DXGI_PRESENT_TEST | DXGI_PRESENT_DO_NOT_WAIT))
        return;
    auto& s = st();
    std::lock_guard g(s.lock);
    auto found = s.chains.find(key);
    if (found == s.chains.end())
        return;
    auto hwnd = found->second.window;
    if (!hwnd) {
        ComPtr<IDXGISwapChain1> sc1;
        if (SUCCEEDED(base->QueryInterface(IID_PPV_ARGS(&sc1))))
            sc1->GetHwnd(&hwnd);
        if (hwnd)
            found->second.window = hwnd;
    }
    static std::atomic_bool first_present = false;
    if (!first_present.exchange(true))
        log("Registered swapchain reached Present; no synchronous title query");
    const auto current_mode = mode();
    static bool capture_verified = false;
    if (current_mode == Mode::Capture && capture_verified)
        return;
    if (current_mode != Mode::Capture) {
        if (!americas_ready(hwnd))
            return;
        static std::atomic_bool window_logged = false;
        if (!window_logged.exchange(true))
            log("Visible process-owned Americas swapchain window detected");
        if (GetForegroundWindow() != hwnd)
            return;
    }
    auto identity = found->second.generation;
    if (s.active && s.active != identity)
        return;
    if (s.owner && s.owner != GetCurrentThreadId())
        return;
    if (current_mode == Mode::Capture)
        log("Capture verification: querying swapchain3");
    ComPtr<IDXGISwapChain3> swap;
    if (FAILED(base->QueryInterface(IID_PPV_ARGS(&swap))))
        return;
    DXGI_SWAP_CHAIN_DESC1 desc{};
    if (FAILED(swap->GetDesc1(&desc)) || desc.Width < 640 || desc.Height < 360 || desc.SampleDesc.Count != 1)
        return;
    HWND actual{};
    if (FAILED(swap->GetHwnd(&actual)) || actual != hwnd)
        return;
    ComPtr<ID3D12Device> swap_device, queue_device;
    if (current_mode == Mode::Capture)
        log("Capture verification: querying swapchain device");
    if (FAILED(swap->GetDevice(IID_PPV_ARGS(&swap_device))))
        return;
    if (current_mode == Mode::Capture)
        log("Capture verification: querying queue device");
    if (FAILED(found->second.queue->GetDevice(IID_PPV_ARGS(&queue_device))))
        return;
    ComPtr<IUnknown> a, b;
    if (FAILED(swap_device.As(&a)) || FAILED(queue_device.As(&b)) || a.Get() != b.Get())
        return;
    if (current_mode == Mode::Capture) {
        capture_verified = true;
        log("Direct queue and live swapchain device match; no renderer attached");
        return;
    }
    // Only verified SDR formats in this first host. No HDR conversion or frame-generation hooks.
    if (desc.Format != DXGI_FORMAT_R8G8B8A8_UNORM && desc.Format != DXGI_FORMAT_B8G8R8A8_UNORM) {
        static bool warned =
            (log("Unsupported swapchain format; rendering skipped (SDR RGBA8/BGRA8 only)"), true);
        (void)warned;
        return;
    }
    if (s.active && desc.Format != s.format) {
        log("swapchain format changed; overlay disabled until restart");
        s.failed = true;
    }
    if (s.failed)
        return;
    struct ComScope {
        HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        ~ComScope() {
            if (SUCCEEDED(hr))
                CoUninitialize();
        }
    } com;
    try {
        if (!s.gfx) {
            s.active = identity;
            s.owner = GetCurrentThreadId();
            s.window = hwnd;
            s.format = desc.Format;
            log("ImGui/DX12 attachment entered");
            s.gfx = std::make_unique<aurora::Dx12>();
            s.gfx->attach(hwnd, found->second.queue.Get(), desc.Format);
            log("ImGui/DX12 attachment completed; no frame submitted yet");
        }
        if (mode() == Mode::Attach)
            return;
        if ((mode() == Mode::Menu || mode() == Mode::Overlay) && !s.ui) {
            auto root = module_dir(self_module) / L"AuroraVI";
            std::filesystem::create_directories(root / L"assets");
            if (mode() == Mode::Overlay) {
                s.scripts = std::make_unique<aurora::Scripts>(root / L"scripts", &aurora::game_bridge());
                log("Lua script manager created; scripts load only on request");
            }
            s.ui = std::make_unique<aurora::Dashboard>(*s.gfx, s.scripts.get(), root / L"assets", true);
            log("Dashboard ready; F7 opens AuroraVI");
        }
        static bool first_frame = true;
        if (first_frame)
            log("First Aurora frame entered");
        s.gfx->frame_overlay(hwnd, desc.Width, desc.Height, (GetAsyncKeyState(VK_F7) & 0x8000) != 0,
                             s.ui && s.ui->visible());
        if (mode() == Mode::Label) {
            auto* draw = ImGui::GetForegroundDrawList();
            draw->AddRectFilled(ImVec2(24, 24), ImVec2(290, 66), IM_COL32(16, 16, 24, 230), 4.0f);
            draw->AddText(ImVec2(36, 35), IM_COL32(174, 139, 255, 255), "AuroraVI Connected");
        } else if (s.ui) {
            s.ui->draw();
            ImGui::GetIO().MouseDrawCursor = s.ui->visible();
        }
        s.gfx->render_overlay(swap.Get());
        if (first_frame) {
            log(mode() == Mode::Label ? "First Aurora label frame completed"
                                      : "First Aurora UI frame completed (menu starts hidden)");
            first_frame = false;
        }
    } catch (const std::exception& e) {
        log(e.what());
        s.failed = true;
    } catch (...) {
        log("overlay disabled after unexpected error");
        s.failed = true;
    }
}
thread_local bool in_present = false;
struct Guard {
    Guard() {
        in_present = true;
    }
    ~Guard() {
        in_present = false;
    }
};
HRESULT STDMETHODCALLTYPE present(IDXGISwapChain* p, UINT sync, UINT flags) {
    auto fn = original<Present>(p, 8);
    if (!fn)
        return E_FAIL;
    if (in_present)
        return fn(p, sync, flags);
    Guard guard;
    if (mode() == Mode::PresentTest) {
        static std::atomic_bool first = false;
        const bool report = !first.exchange(true);
        if (report)
            log("Present pass-through entered");
        auto hr = fn(p, sync, flags);
        if (report)
            log_hr("Present pass-through", hr);
        return hr;
    }
    overlay(p, p, flags);
    static std::atomic_bool capture_reported = false;
    const bool report = mode() == Mode::Capture && !capture_reported.exchange(true);
    if (report)
        log("Capture Present forwarding entered");
    auto hr = fn(p, sync, flags);
    if (report)
        log_hr("Capture Present forwarding", hr);
    return hr;
}
HRESULT STDMETHODCALLTYPE present1(IDXGISwapChain1* p, UINT sync, UINT flags,
                                   const DXGI_PRESENT_PARAMETERS* params) {
    auto fn = original<Present1>(p, 22);
    if (!fn)
        return E_FAIL;
    if (in_present)
        return fn(p, sync, flags, params);
    Guard guard;
    if (mode() == Mode::PresentTest) {
        static std::atomic_bool first = false;
        const bool report = !first.exchange(true);
        if (report)
            log("Present1 pass-through entered");
        auto hr = fn(p, sync, flags, params);
        if (report)
            log_hr("Present1 pass-through", hr);
        return hr;
    }
    overlay(p, p, flags);
    static std::atomic_bool capture_reported = false;
    const bool report = mode() == Mode::Capture && !capture_reported.exchange(true);
    if (report)
        log("Capture Present1 forwarding entered");
    auto hr = fn(p, sync, flags, params);
    if (report)
        log_hr("Capture Present1 forwarding", hr);
    return hr;
}
void register_chain(IUnknown* device, IDXGISwapChain* p, HWND hwnd) {
    try {
        if (!p || !device)
            return;
        const auto m = mode();
        if (m == Mode::Observe) {
            log("Swapchain creation observed; no swapchain hooks installed");
            return;
        }
        // Preserve the tested Present-only path and its original patch order exactly.
        if (m == Mode::PresentTest) {
            patch(p, 8, reinterpret_cast<void*>(&present));
            ComPtr<IDXGISwapChain1> p1;
            if (SUCCEEDED(p->QueryInterface(IID_PPV_ARGS(&p1)))) {
                patch(p1.Get(), 8, reinterpret_cast<void*>(&present));
                patch(p1.Get(), 22, reinterpret_cast<void*>(&present1));
            }
            ComPtr<IDXGISwapChain3> p3;
            if (SUCCEEDED(p->QueryInterface(IID_PPV_ARGS(&p3)))) {
                patch(p3.Get(), 8, reinterpret_cast<void*>(&present));
                patch(p3.Get(), 22, reinterpret_cast<void*>(&present1));
            }
            log("Present-only diagnostics registered; no Release hook or overlay");
            return;
        }
        // Later modes use the same patch set; never patch IUnknown::Release.
        ComPtr<IDXGISwapChain1> p1;
        p->QueryInterface(IID_PPV_ARGS(&p1));
        ComPtr<IDXGISwapChain3> p3;
        p->QueryInterface(IID_PPV_ARGS(&p3));
        {
            log("Direct queue capture entered");
            ComPtr<ID3D12CommandQueue> q;
            if (FAILED(device->QueryInterface(IID_PPV_ARGS(&q))) ||
                q->GetDesc().Type != D3D12_COMMAND_LIST_TYPE_DIRECT) {
                log("Direct queue unavailable; overlay skipped");
                return;
            }
            if (!hwnd && p1)
                p1->GetHwnd(&hwnd);
            DWORD pid = 0;
            if (hwnd)
                GetWindowThreadProcessId(hwnd, &pid);
            if (!hwnd || pid != GetCurrentProcessId()) {
                log("No process-owned HWND; overlay skipped");
                return;
            }
            auto& s = st();
            std::lock_guard g(s.lock);
            // Bound retained queues and do not migrate an already attached renderer.
            // No stored swapchain pointer is dereferenced or AddRef'ed.
            if (s.active || s.chains.size() >= 60) {
                log("Additional swapchain ignored; restart for migration");
                return;
            }
            auto generation = ++s.next_generation;
            s.chains[p] = {q, hwnd, generation};
            if (p1)
                s.chains[p1.Get()] = {q, hwnd, generation};
            if (p3)
                s.chains[p3.Get()] = {q, hwnd, generation};
            log("Direct queue captured; no Release hook installed");
        }
        patch(p, 8, reinterpret_cast<void*>(&present));
        if (p1) {
            patch(p1.Get(), 8, reinterpret_cast<void*>(&present));
            patch(p1.Get(), 22, reinterpret_cast<void*>(&present1));
        }
        if (p3) {
            patch(p3.Get(), 8, reinterpret_cast<void*>(&present));
            patch(p3.Get(), 22, reinterpret_cast<void*>(&present1));
        }
        log("Staged swapchain registered; no Release hook installed");
    } catch (...) {
        log("swapchain registration failed");
    }
}
HRESULT STDMETHODCALLTYPE create(IDXGIFactory* f, IUnknown* q, DXGI_SWAP_CHAIN_DESC* d,
                                 IDXGISwapChain** out) {
    auto fn = original<Create>(f, 10);
    if (!fn)
        return E_FAIL;
    CreateGuard guard;
    if (!guard.nested)
        log("Create swapchain entered");
    auto hr = fn(f, q, d, out);
    if (!guard.nested) {
        log_hr("Create swapchain", hr);
        if (SUCCEEDED(hr) && out && *out)
            register_chain(q, *out, d ? d->OutputWindow : nullptr);
    }
    return hr;
}
HRESULT STDMETHODCALLTYPE create_hwnd(IDXGIFactory2* f, IUnknown* q, HWND w, const DXGI_SWAP_CHAIN_DESC1* d,
                                      const DXGI_SWAP_CHAIN_FULLSCREEN_DESC* fs, IDXGIOutput* r,
                                      IDXGISwapChain1** out) {
    auto fn = original<CreateHwnd>(f, 15);
    if (!fn)
        return E_FAIL;
    CreateGuard guard;
    if (!guard.nested)
        log("CreateHwnd swapchain entered");
    auto hr = fn(f, q, w, d, fs, r, out);
    if (!guard.nested) {
        log_hr("CreateHwnd swapchain", hr);
        if (SUCCEEDED(hr) && out && *out)
            register_chain(q, *out, w);
    }
    return hr;
}
HRESULT STDMETHODCALLTYPE create_core(IDXGIFactory2* f, IUnknown* q, IUnknown* w,
                                      const DXGI_SWAP_CHAIN_DESC1* d, IDXGIOutput* r, IDXGISwapChain1** out) {
    auto fn = original<CreateCore>(f, 16);
    if (!fn)
        return E_FAIL;
    CreateGuard guard;
    if (!guard.nested)
        log("CreateCore swapchain entered");
    auto hr = fn(f, q, w, d, r, out);
    if (!guard.nested) {
        log_hr("CreateCore swapchain", hr);
        if (SUCCEEDED(hr) && out && *out)
            register_chain(q, *out, nullptr);
    }
    return hr;
}
HRESULT STDMETHODCALLTYPE create_composition(IDXGIFactory2* f, IUnknown* q, const DXGI_SWAP_CHAIN_DESC1* d,
                                             IDXGIOutput* r, IDXGISwapChain1** out) {
    auto fn = original<CreateComposition>(f, 24);
    if (!fn)
        return E_FAIL;
    CreateGuard guard;
    if (!guard.nested)
        log("CreateComposition swapchain entered");
    auto hr = fn(f, q, d, r, out);
    if (!guard.nested) {
        log_hr("CreateComposition swapchain", hr);
        if (SUCCEEDED(hr) && out && *out)
            register_chain(q, *out, nullptr);
    }
    return hr;
}
void register_factory(IUnknown* p) noexcept {
    try {
        if (!enabled() || !p)
            return;
        static const bool build_logged =
            (log("AuroraVI 0.3.1: native discovery preview; asynchronous window probe; static CRT"), true);
        (void)build_logged;
        if (mode() == Mode::Forward)
            return;
        static bool first = []() {
            char msg[128]{};
            std::snprintf(msg, sizeof(msg), "DXGI factory detected: %s mode", mode_name(mode()));
            log(msg);
            return true;
        }();
        (void)first;
        auto extended = [](IDXGIFactory2* f) {
            patch(f, 10, reinterpret_cast<void*>(&create));
            patch(f, 15, reinterpret_cast<void*>(&create_hwnd));
            patch(f, 16, reinterpret_cast<void*>(&create_core));
            patch(f, 24, reinterpret_cast<void*>(&create_composition));
        };
        ComPtr<IDXGIFactory> f;
        if (SUCCEEDED(p->QueryInterface(IID_PPV_ARGS(&f))))
            patch(f.Get(), 10, reinterpret_cast<void*>(&create));
        ComPtr<IDXGIFactory2> f2;
        if (SUCCEEDED(p->QueryInterface(IID_PPV_ARGS(&f2))))
            extended(f2.Get());
        ComPtr<IDXGIFactory4> f4;
        if (SUCCEEDED(p->QueryInterface(IID_PPV_ARGS(&f4))))
            extended(f4.Get());
        log("Factory registration returned");
    } catch (...) {
        log("factory registration failed");
    }
}
} // namespace
extern "C" FARPROC resolve_dxgi(const char* name) {
    auto m = real_module();
    return m ? GetProcAddress(m, name) : nullptr;
}
// Different C++ symbol names avoid conflicts with dllimport declarations in dxgi.h.
extern "C" HRESULT WINAPI aurora_CreateDXGIFactory(REFIID riid, void** out) {
    using F = HRESULT(WINAPI*)(REFIID, void**);
    auto f = reinterpret_cast<F>(resolve_dxgi("CreateDXGIFactory"));
    if (!f)
        return E_NOINTERFACE;
    if (enabled())
        log("CreateDXGIFactory entered");
    auto hr = f(riid, out);
    if (enabled())
        log_hr("CreateDXGIFactory", hr);
    if (SUCCEEDED(hr) && out && *out)
        register_factory(static_cast<IUnknown*>(*out));
    return hr;
}
extern "C" HRESULT WINAPI aurora_CreateDXGIFactory1(REFIID riid, void** out) {
    using F = HRESULT(WINAPI*)(REFIID, void**);
    auto f = reinterpret_cast<F>(resolve_dxgi("CreateDXGIFactory1"));
    if (!f)
        return E_NOINTERFACE;
    if (enabled())
        log("CreateDXGIFactory1 entered");
    auto hr = f(riid, out);
    if (enabled())
        log_hr("CreateDXGIFactory1", hr);
    if (SUCCEEDED(hr) && out && *out)
        register_factory(static_cast<IUnknown*>(*out));
    return hr;
}
extern "C" HRESULT WINAPI aurora_CreateDXGIFactory2(UINT flags, REFIID riid, void** out) {
    using F = HRESULT(WINAPI*)(UINT, REFIID, void**);
    auto f = reinterpret_cast<F>(resolve_dxgi("CreateDXGIFactory2"));
    if (!f)
        return E_NOINTERFACE;
    if (enabled())
        log("CreateDXGIFactory2 entered");
    auto hr = f(flags, riid, out);
    if (enabled())
        log_hr("CreateDXGIFactory2", hr);
    if (SUCCEEDED(hr) && out && *out)
        register_factory(static_cast<IUnknown*>(*out));
    return hr;
}
// Static CRT DLLs must retain thread attach/detach notifications.
BOOL WINAPI DllMain(HINSTANCE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH)
        self_module = module;
    return TRUE;
}
