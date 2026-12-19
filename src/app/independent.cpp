

#include "ui/dashboard.hpp"
#include "core/game_bridge.hpp"
#include "core/queue_selection.hpp"
#include "platform/backbuffer_evidence.hpp"
#include "ui/composition_layout.hpp"
#include "ui/composition_diagnostics.hpp"
#include "ui/notification_layout.hpp"
#include "ui/wheel_input.hpp"
#include "core/startup_config.hpp"
#include "core/host_profile.hpp"
#ifdef AURORA_UNIVERSAL_DLL
#include "games/universal_bridge.hpp"
#endif
#include <MinHook.h>
#include <imgui_impl_win32.h>
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);
#include <atomic>
#include <chrono>
#include "ui/frame_pacing.hpp"
#include <array>
#include <algorithm>
#include <cstdio>
#include <cwchar>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <stdexcept>
#include <exception>
#include <vector>
#include <objbase.h>
#if defined(_MSC_VER) && defined(_DLL)
#error Independent AuroraVI requires the static CRT.
#endif
using Microsoft::WRL::ComPtr;
namespace {
HMODULE self{};
std::atomic_bool stopping{false};
std::atomic<HWND> game_window{nullptr};
std::atomic<unsigned> phase{
    0};
std::atomic_bool log_first_present{false}, log_capture{false}, log_ambiguous{false}, log_missing{false};
aurora::host_profile::Profile current_profile() noexcept {
    return aurora::host_profile::profile(aurora::game_bridge().identity().target);
}
std::wstring process_filename() {
    std::wstring path(32768, L'\0');
    const auto n = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
    if (!n || n >= path.size()) return {};
    path.resize(n);
    return std::filesystem::path(path).filename().wstring();
}
std::filesystem::path root() {
    std::wstring p(32768, L'\0');
    auto n = GetModuleFileNameW(self, p.data(), static_cast<DWORD>(p.size()));
    if (!n || n >= p.size())
        throw std::runtime_error("DLL path unavailable");
    p.resize(n);
    return std::filesystem::path(p).parent_path() / current_profile().directory;
}
SRWLOCK log_lock = SRWLOCK_INIT;
struct Exclusive {
    SRWLOCK& lock;
    explicit Exclusive(SRWLOCK& l) : lock(l) {
        AcquireSRWLockExclusive(&lock);
    }
    ~Exclusive() {
        ReleaseSRWLockExclusive(&lock);
    }
    Exclusive(const Exclusive&) = delete;
};
void log(const char* msg) noexcept {
    try {
        Exclusive l(log_lock);
        auto p = root();
        std::filesystem::create_directories(p);
        std::ofstream f(p / L"aurora_independent.log", std::ios::app);
        f << "[pid=" << GetCurrentProcessId() << " tid=" << GetCurrentThreadId() << "] " << msg << '\n';
    } catch (...) {
    }
}
void log_hr(const char* msg, HRESULT hr) noexcept {
    char b[200]{};
    std::snprintf(b, sizeof(b), "%s: 0x%08lX", msg, static_cast<unsigned long>(hr));
    log(b);
}
enum class Mode { Observe, Present, Capture, Attach, Label, Menu, Overlay, Composition };
Mode selected = Mode::Composition;
aurora::startup_config::Setting read_setting(const wchar_t* filename, const char* label, bool renderer) {
    auto setting = aurora::startup_config::read(root() / filename, renderer);
    std::string message = std::string(label) + ": " + std::string(setting.value) + " (" +
                          aurora::startup_config::source_name(setting.source) + ")";
    log(message.c_str());
    return setting;
}
Mode read_mode() {
    auto s = read_setting(L"dll_mode.txt", "Renderer", true).value;
    if (s == "present")
        return Mode::Present;
    if (s == "capture")
        return Mode::Capture;
    if (s == "attach")
        return Mode::Attach;
    if (s == "label")
        return Mode::Label;
    if (s == "menu")
        return Mode::Menu;
    if (s == "overlay")
        return Mode::Overlay;
    if (s == "composition")
        return Mode::Composition;
    return Mode::Observe;
}
const char* mode_name() {
    switch (selected) {
    case Mode::Observe:
        return "observe";
    case Mode::Present:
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
    case Mode::Composition:
        return "composition";
    }
    return "unknown";
}

BOOL CALLBACK find_window(HWND h, LPARAM param) {
    DWORD pid{};
    GetWindowThreadProcessId(h, &pid);
    if (pid != GetCurrentProcessId() || !IsWindowVisible(h) || IsIconic(h))
        return TRUE;
    wchar_t title[256]{};
    DWORD_PTR result{};
    if (SendMessageTimeoutW(h, WM_GETTEXT, 256, reinterpret_cast<LPARAM>(title),
                            SMTO_ABORTIFHUNG | SMTO_BLOCK, 100, &result) &&
        result && aurora::host_profile::matches_window(current_profile().target, title)) {
        *reinterpret_cast<HWND*>(param) = h;
        return FALSE;
    }
    return TRUE;
}
#ifdef AURORA_UNIVERSAL_DLL
struct HostDetection {
    std::wstring_view exe;
    HWND window{};
    aurora::GameTarget target = aurora::GameTarget::Unknown;
};
BOOL CALLBACK detect_window(HWND h, LPARAM param) {
    DWORD pid{};
    GetWindowThreadProcessId(h, &pid);
    if (pid != GetCurrentProcessId() || !IsWindowVisible(h) || IsIconic(h)) return TRUE;
    wchar_t title[256]{};
    DWORD_PTR result{};
    if (!SendMessageTimeoutW(h, WM_GETTEXT, 256, reinterpret_cast<LPARAM>(title),
                             SMTO_ABORTIFHUNG | SMTO_BLOCK, 100, &result) || !result) return TRUE;
    auto& detection = *reinterpret_cast<HostDetection*>(param);
    auto target = aurora::host_profile::detect_host(detection.exe, title);
    if (target == aurora::GameTarget::Unknown) return TRUE;
    detection.window = h;
    detection.target = target;
    return FALSE;
}
#endif
using Present = HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain*, UINT, UINT);
using Present1 = HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain1*, UINT, UINT, const DXGI_PRESENT_PARAMETERS*);
using ResetList = HRESULT(STDMETHODCALLTYPE*)(ID3D12GraphicsCommandList*, ID3D12CommandAllocator*,
                                              ID3D12PipelineState*);
using Barrier = void(STDMETHODCALLTYPE*)(ID3D12GraphicsCommandList*, UINT, const D3D12_RESOURCE_BARRIER*);
using Execute = void(STDMETHODCALLTYPE*)(ID3D12CommandQueue*, UINT, ID3D12CommandList* const*);
using CreateHwnd = HRESULT(STDMETHODCALLTYPE*)(IDXGIFactory2*, IUnknown*, HWND, const DXGI_SWAP_CHAIN_DESC1*,
                                               const DXGI_SWAP_CHAIN_FULLSCREEN_DESC*, IDXGIOutput*,
                                               IDXGISwapChain1**);
using Resize1 = HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain3*, UINT, UINT, UINT, DXGI_FORMAT, UINT,
                                            const UINT*, IUnknown* const*);

constexpr GUID queue_binding = {0xf36e73d1, 0x2e39, 0x40eb, {0x9c, 0x8c, 0x46, 0x62, 0x71, 0xf0, 0xe5, 0x33}};
CreateHwnd original_create_hwnd{};
Resize1 original_resize1{};
std::atomic_uint active_resizes{0};
std::atomic_bool binding_error{false};
Present original_present{};
Present1 original_present1{};
Execute original_execute{};
ResetList original_reset{};
Barrier original_barrier{};
constexpr GUID resource_tag = {0x4b2f5cb3, 0xf2aa, 0x49f8, {0x85, 0xd5, 0x9d, 0x19, 0x92, 0x40, 0xbe, 0x11}};
constexpr GUID list_tag = {0x2765b911, 0x7fea, 0x47d4, {0x81, 0xe2, 0xa1, 0xe9, 0xdf, 0x61, 0x1b, 0x50}};
struct ResourceTag {
    std::uint64_t epoch;
    std::uint32_t index;
    std::uint32_t reserved;
};
struct ListTag {
    std::uint64_t epoch{};
    aurora::BufferActivity activity{};
};
template <class T> bool read_tag(ID3D12Object* object, const GUID& key, T& out) noexcept {
    UINT bytes = sizeof(T);
    return object && SUCCEEDED(object->GetPrivateData(key, &bytes, &out)) && bytes == sizeof(T);
}
bool allow_inferred = false;

thread_local bool in_present = false;
struct PresentGuard {
    PresentGuard() {
        in_present = true;
    }
    ~PresentGuard() {
        in_present = false;
    }
};
struct Candidate {
    ComPtr<ID3D12CommandQueue> queue;
    ComPtr<IUnknown> identity, device;
};

struct State {
    SRWLOCK queues = SRWLOCK_INIT, graphics = SRWLOCK_INIT, evidence_lock = SRWLOCK_INIT;
    std::atomic_uint64_t epoch{0};
    std::uint64_t next_epoch = 0;
    std::array<std::atomic<ID3D12Resource*>, 16> buffers{};
    IUnknown* tracked_chain = nullptr;
    unsigned tracked_count = 0;
    aurora::BackbufferEvidence evidence{};
    std::atomic_bool tracking_fault{false};
    bool reported_inference = false, reported_conflict = false, reported_unsupported = false;
    unsigned evidence_frames = 0;
    std::array<Candidate, 32> candidates{};
    size_t count = 0;
    bool overflow = false;
    ComPtr<IUnknown> swap_identity;
    ComPtr<ID3D12CommandQueue> attached_queue;
    std::unique_ptr<aurora::Dx12> gfx;
    std::unique_ptr<aurora::Scripts> scripts;
    std::unique_ptr<aurora::Dashboard> ui;
    DWORD owner = 0;
    DXGI_FORMAT format = DXGI_FORMAT_UNKNOWN;
    bool failed = false;
    ULONGLONG diagnostics_at = 0;
    unsigned diagnostic_calls = 0, diagnostic_rendered = 0;
    const char* diagnostic_stage = "initial";
};
State* state{};
IUnknown* record_queue(ID3D12CommandQueue* q) noexcept {
    if (!q || !state || stopping || in_present)
        return nullptr;
    auto& s = *state;
    {
        Exclusive l(s.queues);
        for (size_t i = 0; i < s.count; ++i)
            if (s.candidates[i].queue.Get() == q)
                return s.candidates[i].identity.Get();
        if (s.overflow)
            return nullptr;
    }
    if (q->GetDesc().Type != D3D12_COMMAND_LIST_TYPE_DIRECT)
        return nullptr;
    ComPtr<ID3D12Device> d;
    ComPtr<IUnknown> id, qid;
    if (FAILED(q->GetDevice(IID_PPV_ARGS(&d))) || FAILED(d.As(&id)) ||
        FAILED(q->QueryInterface(IID_PPV_ARGS(&qid))))
        return nullptr;
    bool full = false, added = false;
    {
        Exclusive l(s.queues);
        for (size_t i = 0; i < s.count; ++i)
            if (s.candidates[i].identity.Get() == qid.Get())
                return s.candidates[i].identity.Get();
        if (s.count == s.candidates.size()) {
            s.overflow = true;
            full = true;
        } else {
            s.candidates[s.count].queue = q;
            s.candidates[s.count].identity = qid;
            s.candidates[s.count].device = id;
            ++s.count;
            added = true;
        }
    }
    if (full)
        log("Queue observation limit reached; inferred association disabled");
    if (added) {
        char b[200]{};
        auto desc = q->GetDesc();
        std::snprintf(b, sizeof(b), "Observed direct queue=%p identity=%p device=%p priority=%d node=%u",
                      static_cast<void*>(q), static_cast<void*>(qid.Get()), static_cast<void*>(id.Get()),
                      static_cast<int>(desc.Priority), desc.NodeMask);
        log(b);
    }
    return added ? qid.Get() : nullptr;
}


std::uint32_t buffer_bit(State& s, ID3D12Resource* r, std::uint64_t epoch) noexcept {
    if (!r || !epoch)
        return 0;
    for (unsigned i = 0; i < s.buffers.size(); ++i)
        if (s.buffers[i].load(std::memory_order_relaxed) == r) {
            ResourceTag tag{};
            if (read_tag(r, resource_tag, tag) && tag.epoch == epoch && tag.index == i)
                return 1u << i;
            break;
        }
    return 0;
}
HRESULT STDMETHODCALLTYPE reset_hook(ID3D12GraphicsCommandList* list, ID3D12CommandAllocator* allocator,
                                     ID3D12PipelineState* pipeline) {
    auto hr = original_reset(list, allocator, pipeline);
    if (SUCCEEDED(hr) && state && !stopping && !in_present) {
        ListTag tag{};
        if (read_tag(list, list_tag, tag)) {
            ListTag empty{};
            if (FAILED(list->SetPrivateData(list_tag, sizeof(empty), &empty)) &&
                !state->tracking_fault.exchange(true))
                log("Command-list marker reset failed; inference blocked");
        }
    }
    return hr;
}
void STDMETHODCALLTYPE barrier_hook(ID3D12GraphicsCommandList* list, UINT count,
                                    const D3D12_RESOURCE_BARRIER* barriers) {
    original_barrier(list, count, barriers);
    if (!state || stopping || in_present || !barriers)
        return;
    auto& s = *state;
    const auto epoch = s.epoch.load();
    if (!epoch || s.tracking_fault.load())
        return;
    aurora::BufferActivity a{};
    for (UINT i = 0; i < count; ++i) {
        const auto& b = barriers[i];
        if (b.Type == D3D12_RESOURCE_BARRIER_TYPE_TRANSITION) {
            const auto& t = b.Transition;
            const auto bit = buffer_bit(s, t.pResource, epoch);
            if (!bit)
                continue;
            a.touched |= bit;
            if (b.Flags != D3D12_RESOURCE_BARRIER_FLAG_NONE ||
                (t.Subresource != D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES && t.Subresource != 0)) {
                a.unsupported |= bit;
                continue;
            }
            if (t.StateBefore == D3D12_RESOURCE_STATE_PRESENT && t.StateAfter != D3D12_RESOURCE_STATE_PRESENT)
                a.enter |= bit;
            if (t.StateAfter == D3D12_RESOURCE_STATE_PRESENT && t.StateBefore != D3D12_RESOURCE_STATE_PRESENT)
                a.exit |= bit;
            constexpr unsigned writable = static_cast<unsigned>(D3D12_RESOURCE_STATE_RENDER_TARGET) |
                                          static_cast<unsigned>(D3D12_RESOURCE_STATE_COPY_DEST) |
                                          static_cast<unsigned>(D3D12_RESOURCE_STATE_RESOLVE_DEST) |
                                          static_cast<unsigned>(D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
            if ((static_cast<unsigned>(t.StateBefore) | static_cast<unsigned>(t.StateAfter)) & writable)
                a.write |= bit;
        } else if (b.Type == D3D12_RESOURCE_BARRIER_TYPE_ALIASING) {
            auto bit = buffer_bit(s, b.Aliasing.pResourceBefore, epoch) |
                       buffer_bit(s, b.Aliasing.pResourceAfter, epoch);
            a.touched |= bit;
            a.unsupported |= bit;
        } else if (b.Type == D3D12_RESOURCE_BARRIER_TYPE_UAV) {
            auto bit = buffer_bit(s, b.UAV.pResource, epoch);
            a.touched |= bit;
            a.unsupported |= bit;
        }
    }
    if (!a.touched || s.epoch.load() != epoch)
        return;
    ListTag tag{};
    if (!read_tag(list, list_tag, tag) || tag.epoch != epoch)
        tag = {};
    tag.epoch = epoch;
    tag.activity.merge(a);
    if (FAILED(list->SetPrivateData(list_tag, sizeof(tag), &tag)) && !s.tracking_fault.exchange(true))
        log("Command-list marker write failed; inference blocked");
}
void STDMETHODCALLTYPE execute_hook(ID3D12CommandQueue* q, UINT count, ID3D12CommandList* const* lists) {

    auto* s = state;
    auto epoch = s && !stopping && !in_present ? s->epoch.load() : 0;
    aurora::BufferActivity activity{};
    if (epoch && lists && !s->tracking_fault.load())
        for (UINT i = 0; i < count; ++i) {
            ListTag tag{};
            if (read_tag(lists[i], list_tag, tag) && tag.epoch == epoch)
                activity.merge(tag.activity);
        }
    original_execute(q, count, lists);
    auto* id = record_queue(q);
    if (epoch && activity.touched && s->epoch.load() == epoch) {
        Exclusive l(s->evidence_lock);
        if (s->epoch.load() == epoch)
            s->evidence.submit(reinterpret_cast<std::uintptr_t>(id), activity);
    }
}


void invalidate_evidence(State& s) noexcept {
    s.epoch.store(0);
    for (auto& p : s.buffers)
        p.store(nullptr);
    Exclusive l(s.evidence_lock);
    s.evidence = {};
    s.tracked_chain = nullptr;
    s.tracked_count = 0;
    s.evidence_frames = 0;
    s.reported_inference = false;
    s.reported_conflict = false;
    s.reported_unsupported = false;
}
bool snapshot_buffers(State& s, IDXGISwapChain3* swap, IUnknown* chain, unsigned count) noexcept {
    if (!count || count > s.buffers.size() || s.tracking_fault.load()) {
        invalidate_evidence(s);
        return false;
    }
    std::array<ComPtr<ID3D12Resource>, 16> refs{};
    const auto epoch = s.epoch.load();
    bool unchanged = epoch && s.tracked_chain == chain && s.tracked_count == count;
    for (unsigned i = 0; i < count; ++i) {
        if (FAILED(swap->GetBuffer(i, IID_PPV_ARGS(&refs[i])))) {
            invalidate_evidence(s);
            return false;
        }
        ResourceTag tag{};
        if (s.buffers[i].load() != refs[i].Get() || !read_tag(refs[i].Get(), resource_tag, tag) ||
            tag.epoch != epoch || tag.index != i)
            unchanged = false;
    }
    if (unchanged)
        return true;
    invalidate_evidence(s);
    const auto next = ++s.next_epoch;
    if (!next) {
        s.tracking_fault.store(true);
        return false;
    }
    for (unsigned i = 0; i < count; ++i) {
        ResourceTag tag{next, i, 0};
        if (FAILED(refs[i]->SetPrivateData(resource_tag, sizeof(tag), &tag))) {
            s.tracking_fault.store(true);
            log("Backbuffer marker failed; inferred rendering disabled");
            return false;
        }
        s.buffers[i].store(refs[i].Get());
    }
    s.tracked_chain = chain;
    s.tracked_count = count;
    s.epoch.store(next);
    char msg[160]{};
    std::snprintf(msg, sizeof(msg),
                  "Backbuffer observation started: %u buffers; waiting for submitted legacy barriers", count);
    log(msg);
    return true;
}
ComPtr<ID3D12CommandQueue> evidence_queue(State& s, IDXGISwapChain3* swap, IUnknown* chain, IUnknown* device,
                                          unsigned count) {
    if (!snapshot_buffers(s, swap, chain, count))
        return {};
    std::uintptr_t id{};
    unsigned streak{};
    std::uint32_t seen{};
    bool conflict{}, unsupported{};
    const auto index = swap->GetCurrentBackBufferIndex();
    {
        Exclusive l(s.evidence_lock);
        id = s.evidence.present(index, count);
        streak = s.evidence.streak;
        seen = s.evidence.seen;
        conflict = s.evidence.conflict;
        unsupported = s.evidence.unsupported;
    }
    ++s.evidence_frames;
    if (conflict && !s.reported_conflict) {
        s.reported_conflict = true;
        log("Backbuffer barriers observed on conflicting or unknown queues; inference blocked");
    }
    if (unsupported && !s.reported_unsupported) {
        s.reported_unsupported = true;
        log("Unsupported backbuffer barrier observed; inference blocked");
    }
    if (s.evidence_frames == 30 || s.evidence_frames == 300 || s.evidence_frames == 1800) {
        char msg[180]{};
        std::snprintf(msg, sizeof(msg),
                      "Backbuffer evidence: frames=%u streak=%u seen_mask=0x%X conflict=%d unsupported=%d",
                      s.evidence_frames, streak, seen, conflict ? 1 : 0, unsupported ? 1 : 0);
        log(msg);
    }
    if (!id || s.tracking_fault.load())
        return {};
    ComPtr<ID3D12CommandQueue> q;
    int priority = 0;
    {
        Exclusive l(s.queues);
        if (s.overflow)
            return {};
        for (size_t i = 0; i < s.count; ++i) {
            auto& candidate = s.candidates[i];
            if (reinterpret_cast<std::uintptr_t>(candidate.identity.Get()) == id &&
                candidate.device.Get() == device) {
                q = candidate.queue;
                break;
            }
        }
    }
    if (q && !s.reported_inference) {
        s.reported_inference = true;
        priority = static_cast<int>(q->GetDesc().Priority);
        char msg[220]{};
        std::snprintf(msg, sizeof(msg),
                      "Consistent backbuffer evidence: queue=%p priority=%d streak=%u seen_mask=0x%X; "
                      "inferred, not DXGI-confirmed",
                      static_cast<void*>(q.Get()), priority, streak, seen);
        log(msg);
    }
    return q;
}


size_t observed_matches(IUnknown* device) {
    auto& s = *state;
    Exclusive l(s.queues);
    return aurora::choose_queue(s.count, s.overflow,
                                [&](size_t i) { return s.candidates[i].device.Get() == device; })
        .matches;
}
ComPtr<ID3D12CommandQueue> validated_queue(IUnknown* input, IDXGISwapChain* swap) noexcept {
    ComPtr<ID3D12CommandQueue> q;
    ComPtr<ID3D12Device> qd, sd;
    ComPtr<IUnknown> qi, si;
    if (!input || !swap || FAILED(input->QueryInterface(IID_PPV_ARGS(&q))) ||
        q->GetDesc().Type != D3D12_COMMAND_LIST_TYPE_DIRECT || FAILED(q->GetDevice(IID_PPV_ARGS(&qd))) ||
        FAILED(swap->GetDevice(IID_PPV_ARGS(&sd))) || FAILED(qd.As(&qi)) || FAILED(sd.As(&si)) ||
        qi.Get() != si.Get())
        return {};
    return q;
}
void publish_binding(IDXGISwapChain* swap, ID3D12CommandQueue* q) noexcept {

    auto hr =
        q ? swap->SetPrivateDataInterface(queue_binding, q) : swap->SetPrivateData(queue_binding, 0, nullptr);
    if (FAILED(hr) && (!q && hr == DXGI_ERROR_NOT_FOUND))
        return;
    if (FAILED(hr)) {
        binding_error.store(true);
        log_hr("Queue binding update failed; rendering disabled", hr);
    }
}
ComPtr<ID3D12CommandQueue> explicit_queue(IDXGISwapChain* swap) noexcept {
    IUnknown* raw = nullptr;
    UINT bytes = sizeof(raw);
    auto hr = swap->GetPrivateData(queue_binding, &bytes, &raw);
    if (FAILED(hr) || !raw)
        return {};
    ComPtr<IUnknown> ref;
    ref.Attach(raw);
    if (bytes != sizeof(raw))
        return {};
    return validated_queue(ref.Get(), swap);
}
HRESULT STDMETHODCALLTYPE create_hwnd_hook(IDXGIFactory2* factory, IUnknown* input, HWND hwnd,
                                           const DXGI_SWAP_CHAIN_DESC1* desc,
                                           const DXGI_SWAP_CHAIN_FULLSCREEN_DESC* fullscreen,
                                           IDXGIOutput* output, IDXGISwapChain1** result) {
    if (!stopping && hwnd == game_window.load())
        log("Target CreateSwapChainForHwnd entered");
    auto hr = original_create_hwnd(factory, input, hwnd, desc, fullscreen, output, result);
    if (SUCCEEDED(hr) && !stopping && hwnd == game_window.load() && result && *result) {
        auto q = validated_queue(input, *result);
        if (q) {
            publish_binding(*result, q.Get());
            if (!binding_error.load())
                log("Exact presentation queue supplied by CreateSwapChainForHwnd");
        } else
            log("CreateSwapChainForHwnd queue not validated; no binding");
    }
    return hr;
}
struct ResizeGuard {
    ResizeGuard() {
        active_resizes.fetch_add(1);
    }
    ~ResizeGuard() {
        active_resizes.fetch_sub(1);
    }
};
HRESULT STDMETHODCALLTYPE resize1_hook(IDXGISwapChain3* swap, UINT count, UINT w, UINT h, DXGI_FORMAT format,
                                       UINT flags, const UINT* masks, IUnknown* const* queues) {
    HWND hwnd{};
    if (stopping || !state || FAILED(swap->GetHwnd(&hwnd)) || hwnd != game_window.load())
        return original_resize1(swap, count, w, h, format, flags, masks, queues);
    log("Target ResizeBuffers1 entered");
    ResizeGuard busy;

    if (in_present) {
        binding_error.store(true);
        log("Nested ResizeBuffers1; rendering disabled");
        return original_resize1(swap, count, w, h, format, flags, masks, queues);
    }
    {
        Exclusive l(state->graphics);
        invalidate_evidence(*state);
        publish_binding(swap, nullptr);
    }
    auto hr = original_resize1(swap, count, w, h, format, flags, masks, queues);
    if (FAILED(hr)) {
        log_hr("ResizeBuffers1 failed; queue binding cleared", hr);
        return hr;
    }

    DXGI_SWAP_CHAIN_DESC1 actual{};
    if (FAILED(swap->GetDesc1(&actual)) || !queues || !count || count > 16 || count != actual.BufferCount) {
        state->tracking_fault.store(true);
        log("ResizeBuffers1 supplied no usable queue array; inference blocked");
        return hr;
    }
    ComPtr<ID3D12CommandQueue> first;
    ComPtr<IUnknown> first_id;
    bool same = aurora::all_buffers_share_queue(actual.BufferCount, [&](size_t i) -> const void* {
        auto q = validated_queue(queues[i], swap);
        ComPtr<IUnknown> id;
        if (!q || FAILED(q.As(&id)))
            return nullptr;
        if (!i) {
            first = q;
            first_id = id;
        }
        return id.Get();
    });
    if (same && first) {
        publish_binding(swap, first.Get());
        if (!binding_error.load())
            log("Exact presentation queue supplied by ResizeBuffers1 (all buffers agree)");
    } else {
        state->tracking_fault.store(true);
        log("ResizeBuffers1 queues differ or are invalid; inference blocked");
    }
    return hr;
}
struct TryLock {
    SRWLOCK& lock;
    bool held;
    explicit TryLock(SRWLOCK& l) : lock(l), held(TryAcquireSRWLockExclusive(&lock) != FALSE) {}
    ~TryLock() {
        if (held)
            ReleaseSRWLockExclusive(&lock);
    }
};
struct ComScope {
    HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    ~ComScope() {
        if (SUCCEEDED(hr))
            CoUninitialize();
    }
};
struct FrameReport {
    State& s;
    explicit FrameReport(State& state) : s(state) {
        ++s.diagnostic_calls;
    }
    ~FrameReport() {
        const auto now = GetTickCount64();
        if (!s.diagnostics_at)
            s.diagnostics_at = now;
        if (now - s.diagnostics_at >= 5000) {
            char b[240]{};
            std::snprintf(
                b, sizeof(b),
                "Native frame diagnostics: target callbacks=%u render calls=%u last=%s owner=%lu current=%lu",
                s.diagnostic_calls, s.diagnostic_rendered, s.diagnostic_stage,
                static_cast<unsigned long>(s.owner), static_cast<unsigned long>(GetCurrentThreadId()));
            log(b);
            s.diagnostics_at = now;
            s.diagnostic_calls = 0;
            s.diagnostic_rendered = 0;
        }
    }
};
void frame(IDXGISwapChain* base, UINT flags) noexcept {
    if (!state || (flags & (DXGI_PRESENT_TEST | DXGI_PRESENT_DO_NOT_WAIT)))
        return;
    auto& s = *state;
    TryLock guard(s.graphics);
    if (!guard.held)
        return;


    if (stopping) {
        if (!s.owner || s.owner == GetCurrentThreadId()) {
            s.ui.reset();
            s.scripts.reset();
            s.gfx.reset();
            s.attached_queue.Reset();
            s.swap_identity.Reset();
            phase.store(7);
        }
        return;
    }
    if (s.failed || binding_error.load() || active_resizes.load())
        return;
    const HWND wanted = game_window.load();
    if (!wanted || !IsWindow(wanted) || !IsWindowVisible(wanted) || IsIconic(wanted))
        return;
    ComPtr<IDXGISwapChain3> swap;
    HWND hwnd{};
    if (FAILED(base->QueryInterface(IID_PPV_ARGS(&swap))) || FAILED(swap->GetHwnd(&hwnd)) || hwnd != wanted)
        return;
    if (!log_first_present.exchange(true))
        log("Americas Present reached (independent DLL)");
    if (selected == Mode::Present)
        return;
    FrameReport report(s);
    s.diagnostic_stage = "owner thread mismatch";
    if (s.owner && s.owner != GetCurrentThreadId())
        return;
    s.diagnostic_stage = "swapchain description rejected";
    DXGI_SWAP_CHAIN_DESC1 desc{};
    if (FAILED(swap->GetDesc1(&desc)) || desc.Width < 640 || desc.Height < 360 || desc.SampleDesc.Count != 1)
        return;
    s.diagnostic_stage = "device or chain query failed";
    ComPtr<ID3D12Device> d;
    ComPtr<IUnknown> id, chain;
    if (FAILED(swap->GetDevice(IID_PPV_ARGS(&d))) || FAILED(d.As(&id)) || FAILED(swap.As(&chain)))
        return;
    s.diagnostic_stage = "waiting for queue evidence";
    auto q = explicit_queue(swap.Get());
    const bool exact = static_cast<bool>(q);
    if (exact) {
        if (s.epoch.load())
            invalidate_evidence(s);
        if (!log_capture.exchange(true)) {
            phase.store(3);
            log("Verified explicit presentation queue; candidate guessing disabled");
        }
    } else {
        const auto matches = observed_matches(id.Get());
        if (matches > 1 && !log_ambiguous.exchange(true))
            log("Multiple same-device direct queues; testing backbuffer activity instead of priority");
        if (!log_missing.exchange(true))
            log("No explicit queue association; observing backbuffer barriers");
        q = evidence_queue(s, swap.Get(), chain.Get(), id.Get(), desc.BufferCount);
        if (!q)
            return;
        if (!log_capture.exchange(true)) {
            phase.store(3);
            log("Backbuffer capture ready; inferred association only");
        }
        if (selected != Mode::Capture && !allow_inferred) {
            static bool warned = false;
            if (!warned) {
                warned = true;
                log("Inferred queue rendering requires allow_inferred_queue.txt = yes; rendering disabled");
            }
            return;
        }
    }
    s.diagnostic_stage = "capture only";
    if (selected == Mode::Capture)
        return;
    s.diagnostic_stage = "not foreground";
    if (GetForegroundWindow() != hwnd)
        return;
    s.diagnostic_stage = "unsupported format";
    if (desc.Format != DXGI_FORMAT_R8G8B8A8_UNORM && desc.Format != DXGI_FORMAT_B8G8R8A8_UNORM)
        return;
    if (s.gfx && (s.swap_identity.Get() != chain.Get() || s.attached_queue.Get() != q.Get() ||
                  s.format != desc.Format)) {
        s.failed = true;
        phase.store(6);
        log("Swapchain/queue/format changed; restart required");
        return;
    }
    try {
        ComScope com;
        if (!s.gfx) {
            s.owner = GetCurrentThreadId();
            s.format = desc.Format;
            s.swap_identity = chain;
            s.attached_queue = q;
            log("Independent ImGui/DX12 attachment entered");
            s.gfx = std::make_unique<aurora::Dx12>();
            s.gfx->attach(hwnd, q.Get(), desc.Format);
            phase.store(4);
            log("Independent attachment completed");
        }
        if (selected == Mode::Attach)
            return;
        if ((selected == Mode::Menu || selected == Mode::Overlay) && !s.ui) {
            auto p = root();
            std::filesystem::create_directories(p / L"assets");
            if (selected == Mode::Overlay)
                s.scripts = std::make_unique<aurora::Scripts>(p / L"scripts", &aurora::game_bridge());
            s.ui = std::make_unique<aurora::Dashboard>(*s.gfx, s.scripts.get(), p / L"assets", true);
            log("Independent dashboard ready; F7 opens Aurora");
        }
        s.gfx->frame_overlay(hwnd, desc.Width, desc.Height, (GetAsyncKeyState(VK_F7) & 0x8000) != 0,
                             s.ui && s.ui->visible());
        if (selected == Mode::Label) {
            auto* draw = ImGui::GetForegroundDrawList();
            draw->AddRectFilled({24, 24}, {340, 66}, IM_COL32(16, 16, 24, 230), 4.0f);
            draw->AddText({36, 35}, IM_COL32(174, 139, 255, 255), "Aurora Independent DLL");
        } else if (s.ui) {
            s.ui->draw();
            ImGui::GetIO().MouseDrawCursor = s.ui->visible();
        }
        s.gfx->render_overlay(swap.Get());
        ++s.diagnostic_rendered;
        s.diagnostic_stage = "render path completed";
        if (phase.exchange(5) != 5)
            log("Independent first frame completed");
    } catch (const std::exception& e) {
        s.failed = true;
        phase.store(6);
        log(e.what());
    } catch (...) {
        s.failed = true;
        phase.store(6);
        log("Independent renderer disabled after exception");
    }
}
HRESULT STDMETHODCALLTYPE present_hook(IDXGISwapChain* p, UINT sync, UINT flags) {
    if (in_present)
        return original_present(p, sync, flags);
    PresentGuard g;
    frame(p, flags);
    auto hr = original_present(p, sync, flags);
    static std::atomic_bool reported = false;
    if (log_first_present.load() && !reported.exchange(true))
        log_hr("Independent Present returned", hr);
    return hr;
}
HRESULT STDMETHODCALLTYPE present1_hook(IDXGISwapChain1* p, UINT sync, UINT flags,
                                        const DXGI_PRESENT_PARAMETERS* params) {
    if (in_present)
        return original_present1(p, sync, flags, params);
    PresentGuard g;
    frame(p, flags);
    auto hr = original_present1(p, sync, flags, params);
    static std::atomic_bool reported = false;
    if (log_first_present.load() && !reported.exchange(true))
        log_hr("Independent Present1 returned", hr);
    return hr;
}


struct HookTargets {
    void* present{};
    void* present1{};
    void* execute{};
    void* create_hwnd{};
    void* resize1{};
    void* reset{};
    void* barrier{};
};
void** vtable(void* p) {
    return *reinterpret_cast<void***>(p);
}
bool get_targets(HookTargets& t) {
    ComPtr<IDXGIFactory2> f;
    ComPtr<ID3D12Device> d;
    ComPtr<ID3D12CommandQueue> q;
    ComPtr<IDXGISwapChain1> swap;
    if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&f))) ||
        FAILED(D3D12CreateDevice(nullptr, D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&d))))
        return false;
    D3D12_COMMAND_QUEUE_DESC qd{};
    qd.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
    if (FAILED(d->CreateCommandQueue(&qd, IID_PPV_ARGS(&q))))
        return false;
    ComPtr<ID3D12CommandAllocator> allocator;
    ComPtr<ID3D12GraphicsCommandList> list;
    if (selected >= Mode::Capture &&
        SUCCEEDED(d->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&allocator))) &&
        SUCCEEDED(d->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, allocator.Get(), nullptr,
                                       IID_PPV_ARGS(&list)))) {
        t.reset = vtable(list.Get())[10];
        t.barrier = vtable(list.Get())[26];
        list->Close();
    }
    HWND w = CreateWindowExW(0, L"STATIC", L"AuroraVI graphics probe", WS_POPUP, 0, 0, 8, 8, nullptr, nullptr,
                             nullptr, nullptr);
    if (!w)
        return false;
    DXGI_SWAP_CHAIN_DESC1 sd{};
    sd.Width = 8;
    sd.Height = 8;
    sd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.SampleDesc.Count = 1;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.BufferCount = 2;
    sd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    auto hr = f->CreateSwapChainForHwnd(q.Get(), w, &sd, nullptr, nullptr, &swap);
    if (SUCCEEDED(hr)) {
        t.present = vtable(swap.Get())[8];
        t.present1 = vtable(swap.Get())[22];
        t.execute = vtable(q.Get())[10];
        t.create_hwnd = vtable(f.Get())[15];
        ComPtr<IDXGISwapChain3> swap3;
        if (SUCCEEDED(swap.As(&swap3)))
            t.resize1 = vtable(swap3.Get())[39];
    }
    swap.Reset();
    DestroyWindow(w);
    return SUCCEEDED(hr) && t.present && t.execute;
}
bool install_hooks() {
    HookTargets t{};
    if (!get_targets(t)) {
        log("Temporary DX12 method probe failed");
        return false;
    }
    if (MH_Initialize() != MH_OK) {
        log("MinHook initialisation refused");
        return false;
    }
    std::vector<void*> created;
    created.reserve(7);
    auto add = [&](void* address, void* detour, void** original) {
        if (!address || MH_CreateHook(address, detour, original) != MH_OK)
            return false;
        created.push_back(address);
        return true;
    };
    bool ok =
        add(t.present, reinterpret_cast<void*>(&present_hook), reinterpret_cast<void**>(&original_present));
    if (ok && t.present1 && t.present1 != t.present)
        ok = add(t.present1, reinterpret_cast<void*>(&present1_hook),
                 reinterpret_cast<void**>(&original_present1));
    if (ok && selected >= Mode::Capture) {
        ok = add(t.execute, reinterpret_cast<void*>(&execute_hook),
                 reinterpret_cast<void**>(&original_execute));
        if (ok)
            ok = add(t.create_hwnd, reinterpret_cast<void*>(&create_hwnd_hook),
                     reinterpret_cast<void**>(&original_create_hwnd));
        if (ok)
            ok = add(t.resize1, reinterpret_cast<void*>(&resize1_hook),
                     reinterpret_cast<void**>(&original_resize1));
        if (ok)
            log("Explicit queue-association hooks prepared (creation / ResizeBuffers1)");
        if (ok)
            ok =
                add(t.reset, reinterpret_cast<void*>(&reset_hook), reinterpret_cast<void**>(&original_reset));
        if (ok)
            ok = add(t.barrier, reinterpret_cast<void*>(&barrier_hook),
                     reinterpret_cast<void**>(&original_barrier));
        if (ok)
            log("Backbuffer observation hooks prepared (legacy ResourceBarrier / Reset / "
                "ExecuteCommandLists)");
    }


    HMODULE pinned{};
    if (ok)
        ok = GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                                reinterpret_cast<LPCWSTR>(&self), &pinned) != FALSE;
    if (ok) {
        for (auto a : created)
            if (MH_QueueEnableHook(a) != MH_OK) {
                ok = false;
                break;
            }
        if (ok)
            ok = MH_ApplyQueued() == MH_OK;
    }
    if (!ok) {
        stopping.store(true);
        for (auto a : created)
            MH_DisableHook(a);
        log("Hook installation failed; rendering disabled");
        return false;
    }
    return true;
}


bool composition_foreground(HWND target, HWND menu) noexcept {
    const HWND foreground = GetForegroundWindow();
    return foreground == target || foreground == menu;
}
void hide_composition(HWND menu, HWND target) {

    const bool had_focus = GetForegroundWindow() == menu;
    ShowWindow(menu, SW_HIDE);
    if (had_focus && IsWindow(target) && !IsIconic(target))
        SetForegroundWindow(target);
}
struct CompositionWheel {
    HWND target{}, window{};
    HHOOK hook{};
    RECT area{};
    bool active = false, attempted = false;
    aurora::WheelInput pending;
    static thread_local CompositionWheel* current;
    static LRESULT CALLBACK callback(int code, WPARAM w, LPARAM l) {
        auto* input = current;
        if (code == HC_ACTION && input && input->active && (w == WM_MOUSEWHEEL || w == WM_MOUSEHWHEEL)) {
            const auto* event = reinterpret_cast<const MSLLHOOKSTRUCT*>(l);
            if (event && composition_foreground(input->target, input->window) &&
                aurora::wheel_inside(event->pt.x, event->pt.y, input->area.left, input->area.top,
                                     input->area.right, input->area.bottom) &&
                WindowFromPoint(event->pt) == input->window) {
                input->pending.add(static_cast<SHORT>(HIWORD(event->mouseData)), w == WM_MOUSEHWHEEL);

                return 1;
            }
        }
        return CallNextHookEx(nullptr, code, w, l);
    }
    CompositionWheel(HWND t, HWND w) : target(t), window(w) {
        current = this;
    }
    ~CompositionWheel() {
        disable();
        current = nullptr;
    }
    void update(const RECT& bounds, int width, int height) {
        const auto r = aurora::composition_layout(width, height);
        area = {bounds.left + r.x, bounds.top + r.y, bounds.left + r.x + r.w, bounds.top + r.y + r.h};
    }
    void enable() {
        active = true;
        if (!attempted) {
            attempted = true;
            hook = SetWindowsHookExW(WH_MOUSE_LL, callback, self, 0);
            if (hook)
                log("Composition wheel routing enabled (menu hover only)");
            else
                log("Composition wheel hook unavailable; using window-message fallback");
        }
    }
    void disable() {
        active = false;
        pending.clear();
        if (hook) {
            UnhookWindowsHookEx(hook);
            hook = nullptr;
        }
        attempted = false;
    }
};
thread_local CompositionWheel* CompositionWheel::current = nullptr;

thread_local aurora::Dx12* composition_graphics = nullptr;
thread_local bool composition_interactive = false;
struct CompositionInputScope {
    explicit CompositionInputScope(aurora::Dx12& gfx) {
        composition_graphics = &gfx;
    }
    ~CompositionInputScope() {
        composition_graphics = nullptr;
    }
};
LRESULT CALLBACK composition_proc(HWND h, UINT m, WPARAM w, LPARAM l) {


    if (m == WM_NCHITTEST || m == WM_MOUSEACTIVATE) {
        if (!composition_interactive) return m == WM_NCHITTEST ? HTTRANSPARENT : MA_NOACTIVATE;
        POINT point{};
        RECT client{};
        if (GetCursorPos(&point) && ScreenToClient(h, &point) && GetClientRect(h, &client)) {
            const auto menu = aurora::composition_layout(client.right, client.bottom);
            if (!aurora::wheel_inside(point.x, point.y, menu.x, menu.y, menu.x + menu.w, menu.y + menu.h))
                return m == WM_NCHITTEST ? HTTRANSPARENT : MA_NOACTIVATEANDEAT;
        }
        if (m == WM_MOUSEACTIVATE) return MA_ACTIVATE;
    }


    if (composition_graphics) {
        switch (m) {
        case WM_KEYDOWN:
        case WM_KEYUP:
        case WM_SYSKEYDOWN:
        case WM_SYSKEYUP:
        case WM_CHAR:
        case WM_SETFOCUS:
        case WM_KILLFOCUS:
            if ((m == WM_KEYDOWN || m == WM_KEYUP || m == WM_SYSKEYDOWN || m == WM_SYSKEYUP) &&
                w == VK_F7)
                break;
            composition_graphics->make_current();
            ImGui_ImplWin32_WndProcHandler(h, m, w, l);
            break;
        default:
            break;
        }
    }
    if (m == WM_MOUSEWHEEL || m == WM_MOUSEHWHEEL) {
        auto* input = CompositionWheel::current;
        if (input && input->active && !input->hook &&
            composition_foreground(input->target, input->window)) {
            POINT point{};
            if (GetCursorPos(&point) &&
                aurora::wheel_inside(point.x, point.y, input->area.left, input->area.top, input->area.right,
                                     input->area.bottom)) {
                input->pending.add(GET_WHEEL_DELTA_WPARAM(w), m == WM_MOUSEHWHEEL);
                return 0;
            }
        }
    }
    if (m == WM_ERASEBKGND)
        return 1;
    if (m == WM_CLOSE) {
        stopping.store(true);
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
struct CompositionWindow {
    HWND hwnd{};
    ATOM atom{};
    ~CompositionWindow() {
        if (hwnd)
            DestroyWindow(hwnd);
        if (atom)
            UnregisterClassW(current_profile().window_class, self);
    }
};
bool client_bounds(HWND target, RECT& bounds) noexcept {
    RECT c{};
    if (!GetClientRect(target, &c))
        return false;
    POINT a{c.left, c.top}, b{c.right, c.bottom};
    if (!ClientToScreen(target, &a) || !ClientToScreen(target, &b))
        return false;
    bounds = {a.x, a.y, b.x, b.y};
    return b.x - a.x >= 640 && b.y - a.y >= 360;
}
void menu_region(HWND window, int width, int height, std::size_t notice_count = 0,
                 bool menu_visible = false, bool speedometer = false, aurora::DrawRect script_hud = {},
                 bool menu_hint = false, const std::array<aurora::DrawRect,3>& visual_regions = {}) {

    const auto layout = aurora::composition_layout(width, height);
    HRGN region = menu_visible ? CreateRectRgn(layout.x, layout.y, layout.x + layout.w, layout.y + layout.h)
                                : CreateRectRgn(0,0,0,0);
    if (!region)
        throw std::runtime_error("Composition window region allocation failed");
    const auto toast = aurora::notification_layout(width, height, notice_count);
    for (std::size_t i = 0; i < toast.count; ++i) {
        const int top = toast.y + static_cast<int>(i) * (toast.height + toast.gap);
        HRGN card = CreateRectRgn(toast.x - 2, top - 2, toast.x + toast.width + 2, top + toast.height + 2);
        if (!card) {
            DeleteObject(region);
            throw std::runtime_error("Notification region allocation failed");
        }
        const int combined = CombineRgn(region, region, card, RGN_OR);
        DeleteObject(card);
        if (combined == ERROR) {
            DeleteObject(region);
            throw std::runtime_error("Notification region combination failed");
        }
    }
    if (menu_hint && !menu_visible) {
        const auto hint = aurora::menu_hint_layout(width, height);
        if (hint.w && hint.h) {
            HRGN card = CreateRectRgn(hint.x, hint.y, hint.x + hint.w, hint.y + hint.h);
            if (!card) { DeleteObject(region); throw std::runtime_error("Menu hint region allocation failed"); }
            const int combined = CombineRgn(region, region, card, RGN_OR);
            DeleteObject(card);
            if (combined == ERROR) { DeleteObject(region); throw std::runtime_error("Menu hint region combination failed"); }
        }
    }
    if (speedometer) {
        const auto hud = aurora::speedometer_layout(width,height);
        HRGN card = CreateRectRgn(hud.x-2,hud.y-2,hud.x+hud.w+2,hud.y+hud.h+2);
        if (!card) { DeleteObject(region); throw std::runtime_error("Speedometer region allocation failed"); }
        const int combined = CombineRgn(region,region,card,RGN_OR);
        DeleteObject(card);
        if (combined == ERROR) { DeleteObject(region); throw std::runtime_error("Speedometer region combination failed"); }
    }
    if(script_hud.w>0&&script_hud.h>0) {
        HRGN hud=CreateRectRgn(script_hud.x,script_hud.y,script_hud.x+script_hud.w,script_hud.y+script_hud.h);
        if(!hud) { DeleteObject(region); throw std::runtime_error("Script HUD region allocation failed"); }
        const int combined=CombineRgn(region,region,hud,RGN_OR); DeleteObject(hud);
        if(combined==ERROR) { DeleteObject(region); throw std::runtime_error("Script HUD region combination failed"); }
    }
    for (const auto& r : visual_regions) {
        if (r.w<=0 || r.h<=0) continue;
        HRGN card = CreateRectRgn(r.x,r.y,r.x+r.w,r.y+r.h);
        if (!card) { DeleteObject(region); throw std::runtime_error("Visual HUD region allocation failed"); }
        const int combined = CombineRgn(region,region,card,RGN_OR);
        DeleteObject(card);
        if (combined == ERROR) { DeleteObject(region); throw std::runtime_error("Visual HUD region combination failed"); }
    }
    if (!SetWindowRgn(window, region, TRUE)) {
        DeleteObject(region);
        throw std::runtime_error("Composition window region failed");
    }
}
void run_composition(HWND target) {


    ComScope com;
    if (FAILED(com.hr))
        throw std::runtime_error("Composition COM initialization failed");
    SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    CompositionWindow win;
    WNDCLASSW wc{};
    wc.lpfnWndProc = composition_proc;
    wc.hInstance = self;
    wc.lpszClassName = current_profile().window_class;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    win.atom = RegisterClassW(&wc);
    if (!win.atom)
        throw std::runtime_error("Composition window class registration failed");
    RECT bounds{};
    while (!stopping && IsWindow(target) && !client_bounds(target, bounds))
        Sleep(100);
    if (stopping || !IsWindow(target)) {
        phase.store(7);
        return;
    }
    int width = bounds.right - bounds.left, height = bounds.bottom - bounds.top;
    win.hwnd =
        CreateWindowExW(WS_EX_NOREDIRECTIONBITMAP | WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT,
                        wc.lpszClassName, current_profile().window_caption, WS_POPUP, bounds.left, bounds.top, width,
                        height, nullptr, nullptr, self, nullptr);
    if (!win.hwnd)
        throw std::runtime_error("Composition window creation failed");
    aurora::Dx12 gfx;
    gfx.init_composition(win.hwnd, static_cast<UINT>(width), static_cast<UINT>(height));
    CompositionInputScope input_scope(gfx);
    auto p = root();
    std::filesystem::create_directories(p / L"assets");
    const auto requested = read_setting(L"game_mode.txt", "Game API", false);


    const auto opt_in_target = current_profile().target == aurora::GameTarget::GtaVEnhanced ||
                               current_profile().target == aurora::GameTarget::GtaVLegacy;
    const auto enhanced_default = opt_in_target && requested.source == aurora::startup_config::Source::Default;
    if (enhanced_default)
        log(current_profile().target == aurora::GameTarget::GtaVLegacy
                ? "Legacy effective game mode: off (explicit opt-in required)"
                : "Enhanced effective game mode: off (explicit opt-in required)");
    const bool rdr2_ui_only = current_profile().target == aurora::GameTarget::Rdr2;
    const bool rdr2_native_opt_in = rdr2_ui_only && aurora::startup_config::rdr2_native_opt_in(requested);
    if (rdr2_native_opt_in)
        log("RDR2: starting requested native player provider (off if any check fails)");
    else if (rdr2_ui_only)
        log("RDR2: independent composition UI only; gameplay adapter unavailable");
    aurora::initialise_game_bridge(rdr2_ui_only ? (rdr2_native_opt_in ? "composition-ui-native" : "composition-ui") :
                                  enhanced_default ? "off" : requested.value.data(), log);
    aurora::Scripts scripts(p / L"scripts", &aurora::game_bridge());
    aurora::Dashboard ui(gfx, &scripts, p / L"assets", true, &aurora::game_bridge());
    ui.enable_session_stop();
    menu_region(win.hwnd, width, height);
    CompositionWheel wheel(target, win.hwnd);
    wheel.update(bounds, width, height);
    phase.store(4);
    log("Independent DirectComposition host ready; no game graphics hooks or shared GPU resources; F7 opens "
        "Aurora");
    bool shown = false, first = false, wait_release = false;
    std::size_t clipped_notices = 0;
    bool clipped_menu = false, clipped_speedometer = false, clipped_menu_hint = false;
    aurora::DrawRect clipped_script_hud{};
    std::array<aurora::DrawRect,3> clipped_visual_regions{};
    composition_interactive = false;
    aurora::ui::CompositionDiagnostics diag{};
    using Clock = std::chrono::steady_clock;
    auto next_report = Clock::now() + std::chrono::seconds(5);
    Clock::time_point previous_present{};
    auto ms = [](Clock::duration value) { return std::chrono::duration<double, std::milli>(value).count(); };
    auto report = [&](Clock::time_point now) {
        if (now < next_report) return;
        char line[768]{};
        std::snprintf(line, sizeof(line),
            "OverlayDiag: frames=%llu slow=%llu inactive=%llu focus_miss=%llu target_hidden=%llu "
            "minimised=%llu invalid_bounds=%llu shows=%llu hide_inactive=%llu hide_empty=%llu "
            "regions=%llu moves=%llu resizes=%llu present_nonzero=%llu last_status=0x%08lX ready_waits=%llu ready_timeouts=%llu "
            "max_draw_ms=%.2f max_render_ms=%.2f max_frame_ms=%.2f max_present_gap_ms=%.2f",
            static_cast<unsigned long long>(diag.frames), static_cast<unsigned long long>(diag.slow_frames),
            static_cast<unsigned long long>(diag.inactive_polls), static_cast<unsigned long long>(diag.focus_misses),
            static_cast<unsigned long long>(diag.hidden_targets), static_cast<unsigned long long>(diag.minimised_targets),
            static_cast<unsigned long long>(diag.invalid_bounds), static_cast<unsigned long long>(diag.shows),
            static_cast<unsigned long long>(diag.hides_inactive), static_cast<unsigned long long>(diag.hides_empty),
            static_cast<unsigned long long>(diag.region_updates), static_cast<unsigned long long>(diag.bounds_updates),
            static_cast<unsigned long long>(diag.resize_count), static_cast<unsigned long long>(diag.nonstandard_presents),
            static_cast<unsigned long>(diag.last_nonstandard_present),
            static_cast<unsigned long long>(diag.frame_ready_waits), static_cast<unsigned long long>(diag.frame_ready_timeouts),
            diag.max_draw_ms, diag.max_render_ms,
            diag.max_frame_ms, diag.max_present_gap_ms);
        log(line);


        if (current_profile().target == aurora::GameTarget::GtaVI) {
            const auto lights = aurora::game_bridge().custom_underglow_status();
            const auto& c = lights.cadence;
            if (lights.active || c.submitted || c.paused || c.wrong_thread) {
                const auto stamp = GetTickCount64();
                const auto age = c.have_frame && stamp >= c.last_submit_ms ? stamp-c.last_submit_ms : 0;
                std::snprintf(line,sizeof(line),"UnderglowDiag: active=%d submitted=%llu skipped=%llu duplicate=%llu paused=%llu wrong_thread=%llu max_gap_ms=%llu last_submit_age_ms=%llu lights=%u/%u",
                    int(lights.active),static_cast<unsigned long long>(c.submitted),static_cast<unsigned long long>(c.skipped),
                    static_cast<unsigned long long>(c.duplicates),static_cast<unsigned long long>(c.paused),static_cast<unsigned long long>(c.wrong_thread),
                    static_cast<unsigned long long>(c.max_gap_ms),static_cast<unsigned long long>(age),lights.lights,lights.requested_lights);
                log(line);
            }
        }
        diag = {};
        next_report = now + std::chrono::seconds(5);
    };
    log(gfx.compositor_paced()?"OverlayDiag: compositor frame-ready pacing enabled":"OverlayDiag: software frame pacing fallback");
    while (!stopping && IsWindow(target)) {
        const auto frame_start = std::chrono::steady_clock::now();
        MSG msg{};
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                stopping.store(true);
                break;
            }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if (stopping)
            break;
        RECT next{};
        const bool target_visible = IsWindowVisible(target) != FALSE;
        const bool target_iconic = IsIconic(target) != FALSE;
        const bool foreground = composition_foreground(target, win.hwnd);
        const bool valid_bounds = client_bounds(target, next);
        const bool active = target_visible && !target_iconic && foreground && valid_bounds;
        if (!active) {
            diag.inactive(target_visible, target_iconic, foreground, valid_bounds);
            wheel.disable();
            if (shown) {
                ++diag.hides_inactive;
                hide_composition(win.hwnd, target);
                shown = false;
            }
            previous_present = {};
            wait_release = true;
            report(Clock::now());
            Sleep(25);
            continue;
        }
        const int nw = next.right - next.left, nh = next.bottom - next.top;
        if (!EqualRect(&bounds, &next)) {
            ++diag.bounds_updates;
            if (nw != width || nh != height) {
                ++diag.resize_count;
                ++diag.region_updates;
                gfx.resize(static_cast<UINT>(nw), static_cast<UINT>(nh));
                menu_region(win.hwnd, nw, nh, clipped_notices, clipped_menu, clipped_speedometer, clipped_script_hud, clipped_menu_hint, clipped_visual_regions);
                width = nw;
                height = nh;
            }
            if (!SetWindowPos(win.hwnd, HWND_TOPMOST, next.left, next.top, nw, nh, SWP_NOACTIVATE))
                throw std::runtime_error("Composition window reposition failed");
            bounds = next;
            wheel.update(bounds, width, height);
        }


        bool frame_ready = false;
        if (shown && gfx.compositor_paced()) {
            ++diag.frame_ready_waits;
            frame_ready = gfx.wait_composition_frame();
            if (!frame_ready) ++diag.frame_ready_timeouts;
        }
        const bool down = (GetAsyncKeyState(VK_F7) & 0x8000) != 0;
        if (!down)
            wait_release = false;
        const auto delta = wheel.pending.take();
        const auto draw_start = Clock::now();
        gfx.frame_overlay(target, static_cast<UINT>(width), static_cast<UINT>(height), down && !wait_release,
                          false, delta.x, delta.y);
        ui.draw();
        const auto draw_done = Clock::now();
        if (ui.session_stop_requested()) {


            ImGui::Render();
            log("Settings: session stop requested; DLL remains pinned");
            stopping.store(true);
            break;
        }
        const bool interactive = ui.visible();
        if (interactive != composition_interactive) {
            composition_interactive = interactive;
            auto ex = GetWindowLongPtrW(win.hwnd,GWL_EXSTYLE);
            const auto flags = WS_EX_NOACTIVATE | WS_EX_TRANSPARENT;
            SetWindowLongPtrW(win.hwnd,GWL_EXSTYLE,interactive ? ex & ~flags : ex | flags);
            SetWindowPos(win.hwnd,nullptr,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE|SWP_FRAMECHANGED);
            if (!interactive && GetForegroundWindow() == win.hwnd) SetForegroundWindow(target);
        }
        if (ui.drawn_notice_count() != clipped_notices || interactive != clipped_menu ||
            ui.speedometer_drawn() != clipped_speedometer || ui.script_hud_bounds() != clipped_script_hud ||
            ui.menu_hint_drawn() != clipped_menu_hint || ui.visual_regions() != clipped_visual_regions) {
            clipped_notices = ui.drawn_notice_count();
            clipped_menu = interactive;
            clipped_speedometer = ui.speedometer_drawn();
            clipped_menu_hint = ui.menu_hint_drawn();
            clipped_script_hud = ui.script_hud_bounds();
            clipped_visual_regions = ui.visual_regions();
            ++diag.region_updates;
            menu_region(win.hwnd, width, height, clipped_notices, clipped_menu, clipped_speedometer, clipped_script_hud, clipped_menu_hint, clipped_visual_regions);
        }
        if (interactive) wheel.enable(); else wheel.disable();
        const bool has_visuals = std::any_of(clipped_visual_regions.begin(),clipped_visual_regions.end(),[](const auto& r){return r.w>0 && r.h>0;});
        if (interactive || clipped_notices || clipped_speedometer || clipped_menu_hint || has_visuals || (clipped_script_hud.w>0&&clipped_script_hud.h>0)) {
            if (!shown) {
                if (!SetWindowPos(win.hwnd, HWND_TOPMOST, bounds.left, bounds.top, width, height,
                                  SWP_NOACTIVATE | SWP_SHOWWINDOW))
                    throw std::runtime_error("Composition window show failed");
                shown = true;
                ++diag.shows;
            }
            const auto render_start = Clock::now();
            const auto result = gfx.render();
            const auto presented = Clock::now();
            const double gap = previous_present == Clock::time_point{} ? 0.0 : ms(presented - previous_present);
            diag.presented(ms(draw_done - draw_start), ms(presented - render_start),
                           ms(presented - frame_start), gap, static_cast<std::uint32_t>(result));
            previous_present = presented;
            if (!first) {
                first = true;
                phase.store(5);
                log("First independent composition frame presented");
            }
        } else {
            ImGui::Render();
            wheel.disable();
            if (shown) {
                ++diag.hides_empty;
                hide_composition(win.hwnd, target);
                shown = false;
            }
            previous_present = {};
        }
        report(Clock::now());

        const auto elapsed = std::chrono::steady_clock::now() - frame_start;
        const auto delay = shown && frame_ready ? std::chrono::milliseconds(0) : aurora::ui::remaining_frame_sleep(elapsed);
        if (delay.count() > 0) Sleep(static_cast<DWORD>(delay.count()));
    }
    wheel.disable();
    composition_interactive = false;
    if (shown)
        hide_composition(win.hwnd, target);
    aurora::stop_game_bridge();
    scripts.unload_all();
    gfx.wait();
    log("Independent composition host stopping; DLL remains pinned");
}
DWORD WINAPI startup(void*) noexcept {
    try {

        HMODULE pin{};
        if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                                reinterpret_cast<LPCWSTR>(&self), &pin))
            return 1;
#ifdef AURORA_UNIVERSAL_DLL
        const auto exe = process_filename();
        if (exe.empty()) { phase.store(6); return 1; }
        HostDetection detection{exe};
        phase.store(1);
        log("Universal host waiting for a matching process-owned visible game window");
        while (!stopping && !detection.window) {
            EnumWindows(detect_window, reinterpret_cast<LPARAM>(&detection));
            if (!detection.window) Sleep(250);
        }
        if (stopping) { phase.store(7); return 0; }
        if (!aurora::select_game_backend(detection.target)) { phase.store(6); return 1; }
        log("Universal backend selected");
#endif
        log("Aurora 0.6.1 universal host; static CRT; no DXGI proxy");
        const auto profile = current_profile();
        if (!aurora::host_profile::matches_process(profile.target, process_filename())) {
            log("Target process does not match this DLL; startup refused");
            phase.store(6);
            return 1;
        }
        selected = read_mode();

        if (profile.composition_only && selected != Mode::Composition && selected != Mode::Observe) {
            log("Preview target supports composition or observe only; falling back to observe");
            selected = Mode::Observe;
        }
        if (selected != Mode::Composition) {
            std::ifstream f(root() / L"allow_inferred_queue.txt");
            std::string value;
            f >> value;
            allow_inferred = value == "yes";
        }
        log(mode_name());
        phase.store(1);
        log(aurora::game_display_name(profile.target));
        log("Waiting for a matching process-owned visible game window");
        HWND w{};
        while (!stopping && !w) {
            EnumWindows(find_window, reinterpret_cast<LPARAM>(&w));
            if (!w)
                Sleep(250);
        }
        if (stopping) {
            phase.store(7);
            return 0;
        }
        game_window.store(w);
        log("Matching game window confirmed by worker");
        if (selected == Mode::Observe) {
            phase.store(2);
            log("Observation complete; no graphics hooks installed");
            return 0;
        }
        if (selected == Mode::Composition) {
            run_composition(w);

            phase.store(7);
            log("Independent composition host stopped");
            return 0;
        }
        if (stopping) {
            phase.store(7);
            return 0;
        }
        state = new State;
        phase.store(2);
        if (!install_hooks()) {
            phase.store(6);
            return 1;
        }
        log("Independent graphics hooks installed");
        if (selected == Mode::Overlay && !stopping) {
            std::ifstream f(root() / L"game_mode.txt");
            std::string requested = "off";
            if (f >> requested) {
                if (requested == "native-readonly" || requested == "native-player" ||
                    requested == "native-vehicle")
                    log("Live native probe requires composition mode");
                else
                    aurora::initialise_game_bridge(requested.c_str(), log);
            }
        }
        return 0;
    } catch (const std::exception& e) {
        aurora::stop_game_bridge();
        log(e.what());
        phase.store(6);
        return 1;
    } catch (...) {
        aurora::stop_game_bridge();
        log("Independent startup failed");
        phase.store(6);
        return 1;
    }
}
}
extern "C" __declspec(dllexport) unsigned WINAPI Aurora_Status() noexcept {
    return phase.load();
}
extern "C" __declspec(dllexport) void WINAPI Aurora_Stop() noexcept {
    stopping.store(true);
    aurora::stop_game_bridge();
}
extern "C" __declspec(dllexport) unsigned WINAPI AuroraVI_Status() noexcept {
    return phase.load();
}
extern "C" __declspec(dllexport) void WINAPI AuroraVI_Stop() noexcept {
    stopping.store(true);
    aurora::stop_game_bridge();
}

BOOL WINAPI DllMain(HINSTANCE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        self = module;
        if (HANDLE t = CreateThread(nullptr, 0, startup, nullptr, 0, nullptr))
            CloseHandle(t);
    }
    return TRUE;
}
