// Independent, opt-in offline graphics host. No DXGI export forwarding.
// Late-attachment approach informed by KillianG's MIT GTA6 Mod SDK (see licenses).
#include "dashboard.hpp"
#include "game_bridge.hpp"
#include "queue_selection.hpp"
#include "backbuffer_evidence.hpp"
#include <MinHook.h>
#include <atomic>
#include <array>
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
std::atomic<unsigned> phase{0}; // 0 loading, 1 waiting, 2 hooks ready, 3 capture, 4 attached, 5 rendered, 6 failed, 7 stopped
std::atomic_bool log_first_present{false}, log_capture{false}, log_ambiguous{false}, log_missing{false};
std::filesystem::path root(){std::wstring p(32768,L'\0');auto n=GetModuleFileNameW(self,p.data(),static_cast<DWORD>(p.size()));if(!n||n>=p.size())throw std::runtime_error("DLL path unavailable");p.resize(n);return std::filesystem::path(p).parent_path()/L"AuroraVI";}
SRWLOCK log_lock=SRWLOCK_INIT;
struct Exclusive {SRWLOCK& lock;explicit Exclusive(SRWLOCK& l):lock(l){AcquireSRWLockExclusive(&lock);}~Exclusive(){ReleaseSRWLockExclusive(&lock);}Exclusive(const Exclusive&)=delete;};
void log(const char* msg) noexcept {try{Exclusive l(log_lock);auto p=root();std::filesystem::create_directories(p);std::ofstream f(p/L"aurora_independent.log",std::ios::app);f<<"[pid="<<GetCurrentProcessId()<<" tid="<<GetCurrentThreadId()<<"] "<<msg<<'\n';}catch(...){} }
void log_hr(const char* msg,HRESULT hr) noexcept {char b[200]{};std::snprintf(b,sizeof(b),"%s: 0x%08lX",msg,static_cast<unsigned long>(hr));log(b);}
enum class Mode { Observe, Present, Capture, Attach, Label, Menu, Overlay };
Mode selected=Mode::Observe; // published before hooks are enabled
Mode read_mode(){std::ifstream f(root()/L"dll_mode.txt");std::string s;f>>s;if(s=="present")return Mode::Present;if(s=="capture")return Mode::Capture;if(s=="attach")return Mode::Attach;if(s=="label")return Mode::Label;if(s=="menu")return Mode::Menu;if(s=="overlay")return Mode::Overlay;return Mode::Observe;}
const char* mode_name(){switch(selected){case Mode::Observe:return "observe";case Mode::Present:return "present";case Mode::Capture:return "capture";case Mode::Attach:return "attach";case Mode::Label:return "label";case Mode::Menu:return "menu";case Mode::Overlay:return "overlay";}return "unknown";}
bool game_process(){wchar_t p[32768]{};auto n=GetModuleFileNameW(nullptr,p,32768);if(!n||n>=32768)return false;return _wcsicmp(std::filesystem::path(p).filename().c_str(),L"darner.exe")==0;}
// Case-insensitive substring match; Darner appends live FPS and build details.
bool matches_game_title(const wchar_t* title) noexcept {
    constexpr wchar_t marker[]=L"Americas | Darner";
    constexpr size_t count=sizeof(marker)/sizeof(marker[0])-1;
    for (const wchar_t* p=title; *p; ++p) {
        if (_wcsnicmp(p,marker,count)==0) return true;
    }
    return false;
}
// Worker-only title lookup. No render-thread synchronous window messages.
BOOL CALLBACK find_window(HWND h,LPARAM param){DWORD pid{};GetWindowThreadProcessId(h,&pid);if(pid!=GetCurrentProcessId()||!IsWindowVisible(h)||IsIconic(h))return TRUE;wchar_t title[256]{};DWORD_PTR result{};
    if(SendMessageTimeoutW(h,WM_GETTEXT,256,reinterpret_cast<LPARAM>(title),SMTO_ABORTIFHUNG|SMTO_BLOCK,100,&result)&&result&&matches_game_title(title)){*reinterpret_cast<HWND*>(param)=h;return FALSE;}return TRUE;}
using Present=HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain*,UINT,UINT);
using Present1=HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain1*,UINT,UINT,const DXGI_PRESENT_PARAMETERS*);
using ResetList=HRESULT(STDMETHODCALLTYPE*)(ID3D12GraphicsCommandList*,ID3D12CommandAllocator*,ID3D12PipelineState*);
using Barrier=void(STDMETHODCALLTYPE*)(ID3D12GraphicsCommandList*,UINT,const D3D12_RESOURCE_BARRIER*);
using Execute=void(STDMETHODCALLTYPE*)(ID3D12CommandQueue*,UINT,ID3D12CommandList* const*);
using CreateHwnd=HRESULT(STDMETHODCALLTYPE*)(IDXGIFactory2*,IUnknown*,HWND,const DXGI_SWAP_CHAIN_DESC1*,const DXGI_SWAP_CHAIN_FULLSCREEN_DESC*,IDXGIOutput*,IDXGISwapChain1**);
using Resize1=HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain3*,UINT,UINT,UINT,DXGI_FORMAT,UINT,const UINT*,IUnknown* const*);
// Private data is owned by the swapchain, not by a map of potentially stale addresses.
constexpr GUID queue_binding={0xf36e73d1,0x2e39,0x40eb,{0x9c,0x8c,0x46,0x62,0x71,0xf0,0xe5,0x33}};
CreateHwnd original_create_hwnd{}; Resize1 original_resize1{};
std::atomic_uint active_resizes{0};
std::atomic_bool binding_error{false};
Present original_present{};Present1 original_present1{};Execute original_execute{};
ResetList original_reset{};Barrier original_barrier{};
constexpr GUID resource_tag={0x4b2f5cb3,0xf2aa,0x49f8,{0x85,0xd5,0x9d,0x19,0x92,0x40,0xbe,0x11}};
constexpr GUID list_tag={0x2765b911,0x7fea,0x47d4,{0x81,0xe2,0xa1,0xe9,0xdf,0x61,0x1b,0x50}};
struct ResourceTag{std::uint64_t epoch;std::uint32_t index;std::uint32_t reserved;};
struct ListTag{std::uint64_t epoch{};aurora::BufferActivity activity{};};
template<class T> bool read_tag(ID3D12Object* object,const GUID& key,T& out) noexcept{
    UINT bytes=sizeof(T);return object&&SUCCEEDED(object->GetPrivateData(key,&bytes,&out))&&bytes==sizeof(T);
}
bool allow_inferred=false; // separate explicit opt-in for GPU use of observational evidence

thread_local bool in_present=false;
struct PresentGuard{PresentGuard(){in_present=true;}~PresentGuard(){in_present=false;}};
struct Candidate{ComPtr<ID3D12CommandQueue> queue;ComPtr<IUnknown> identity,device;};
// Intentionally process-lifetime: never release live graphics references in DllMain.
struct State{
    SRWLOCK queues=SRWLOCK_INIT,graphics=SRWLOCK_INIT,evidence_lock=SRWLOCK_INIT;
    std::atomic_uint64_t epoch{0};std::uint64_t next_epoch=0;
    std::array<std::atomic<ID3D12Resource*>,16> buffers{}; // non-owning identity hints, never dereferenced
    IUnknown* tracked_chain=nullptr;unsigned tracked_count=0;
    aurora::BackbufferEvidence evidence{};
    std::atomic_bool tracking_fault{false};
    bool reported_inference=false,reported_conflict=false,reported_unsupported=false;
    unsigned evidence_frames=0;
    std::array<Candidate,32> candidates{};size_t count=0;bool overflow=false;
    ComPtr<IUnknown> swap_identity;ComPtr<ID3D12CommandQueue> attached_queue;
    std::unique_ptr<aurora::Dx12> gfx;std::unique_ptr<aurora::Scripts> scripts;std::unique_ptr<aurora::Dashboard> ui;
    DWORD owner=0;DXGI_FORMAT format=DXGI_FORMAT_UNKNOWN;bool failed=false;
};
State* state{}; // allocated before hook installation; never freed under loader lock
IUnknown* record_queue(ID3D12CommandQueue* q) noexcept {
    if(!q||!state||stopping||in_present)return nullptr;auto& s=*state;
    {Exclusive l(s.queues);for(size_t i=0;i<s.count;++i)if(s.candidates[i].queue.Get()==q)return s.candidates[i].identity.Get();if(s.overflow)return nullptr;}
    if(q->GetDesc().Type!=D3D12_COMMAND_LIST_TYPE_DIRECT)return nullptr;
    ComPtr<ID3D12Device> d;ComPtr<IUnknown> id,qid;if(FAILED(q->GetDevice(IID_PPV_ARGS(&d)))||FAILED(d.As(&id))||FAILED(q->QueryInterface(IID_PPV_ARGS(&qid))))return nullptr;
    bool full=false,added=false;{Exclusive l(s.queues);for(size_t i=0;i<s.count;++i)if(s.candidates[i].identity.Get()==qid.Get())return s.candidates[i].identity.Get();if(s.count==s.candidates.size()){s.overflow=true;full=true;}else{s.candidates[s.count].queue=q;s.candidates[s.count].identity=qid;s.candidates[s.count].device=id;++s.count;added=true;}}
    if(full)log("Queue observation limit reached; inferred association disabled");if(added){char b[200]{};auto desc=q->GetDesc();std::snprintf(b,sizeof(b),"Observed direct queue=%p identity=%p device=%p priority=%d node=%u",static_cast<void*>(q),static_cast<void*>(qid.Get()),static_cast<void*>(id.Get()),static_cast<int>(desc.Priority),desc.NodeMask);log(b);}
    return added?qid.Get():nullptr; // candidate owns the COM identity until process exit
}
// Match only known backbuffer addresses and their object-owned generation tags.
// No references to backbuffers survive the Present callback.
std::uint32_t buffer_bit(State& s,ID3D12Resource* r,std::uint64_t epoch) noexcept{
    if(!r||!epoch)return 0;
    for(unsigned i=0;i<s.buffers.size();++i)if(s.buffers[i].load(std::memory_order_relaxed)==r){
        ResourceTag tag{};if(read_tag(r,resource_tag,tag)&&tag.epoch==epoch&&tag.index==i)return 1u<<i;
        break;
    }return 0;
}
HRESULT STDMETHODCALLTYPE reset_hook(ID3D12GraphicsCommandList* list,ID3D12CommandAllocator* allocator,ID3D12PipelineState* pipeline){
    auto hr=original_reset(list,allocator,pipeline);
    if(SUCCEEDED(hr)&&state&&!stopping&&!in_present){ListTag tag{};if(read_tag(list,list_tag,tag)){
        ListTag empty{};if(FAILED(list->SetPrivateData(list_tag,sizeof(empty),&empty))&&!state->tracking_fault.exchange(true))log("Command-list marker reset failed; inference blocked");
    }}return hr;
}
void STDMETHODCALLTYPE barrier_hook(ID3D12GraphicsCommandList* list,UINT count,const D3D12_RESOURCE_BARRIER* barriers){
    original_barrier(list,count,barriers);
    if(!state||stopping||in_present||!barriers)return;auto& s=*state;
    const auto epoch=s.epoch.load();if(!epoch||s.tracking_fault.load())return;
    aurora::BufferActivity a{};
    for(UINT i=0;i<count;++i){const auto& b=barriers[i];
        if(b.Type==D3D12_RESOURCE_BARRIER_TYPE_TRANSITION){const auto& t=b.Transition;
            const auto bit=buffer_bit(s,t.pResource,epoch);if(!bit)continue;
            a.touched|=bit;
            if(b.Flags!=D3D12_RESOURCE_BARRIER_FLAG_NONE||(t.Subresource!=D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES&&t.Subresource!=0)){a.unsupported|=bit;continue;}
            if(t.StateBefore==D3D12_RESOURCE_STATE_PRESENT&&t.StateAfter!=D3D12_RESOURCE_STATE_PRESENT)a.enter|=bit;
            if(t.StateAfter==D3D12_RESOURCE_STATE_PRESENT&&t.StateBefore!=D3D12_RESOURCE_STATE_PRESENT)a.exit|=bit;
            constexpr unsigned writable=static_cast<unsigned>(D3D12_RESOURCE_STATE_RENDER_TARGET)|static_cast<unsigned>(D3D12_RESOURCE_STATE_COPY_DEST)|static_cast<unsigned>(D3D12_RESOURCE_STATE_RESOLVE_DEST)|static_cast<unsigned>(D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
            if((static_cast<unsigned>(t.StateBefore)|static_cast<unsigned>(t.StateAfter))&writable)a.write|=bit;
        }else if(b.Type==D3D12_RESOURCE_BARRIER_TYPE_ALIASING){auto bit=buffer_bit(s,b.Aliasing.pResourceBefore,epoch)|buffer_bit(s,b.Aliasing.pResourceAfter,epoch);a.touched|=bit;a.unsupported|=bit;}
        else if(b.Type==D3D12_RESOURCE_BARRIER_TYPE_UAV){auto bit=buffer_bit(s,b.UAV.pResource,epoch);a.touched|=bit;a.unsupported|=bit;}
    }
    if(!a.touched||s.epoch.load()!=epoch)return;
    ListTag tag{};if(!read_tag(list,list_tag,tag)||tag.epoch!=epoch)tag={};tag.epoch=epoch;tag.activity.merge(a);
    if(FAILED(list->SetPrivateData(list_tag,sizeof(tag),&tag))&&!s.tracking_fault.exchange(true))log("Command-list marker write failed; inference blocked");
}
void STDMETHODCALLTYPE execute_hook(ID3D12CommandQueue* q,UINT count,ID3D12CommandList* const* lists){
    // Read before forwarding, since a list may be reset immediately after submission.
    auto* s=state;auto epoch=s&&!stopping&&!in_present?s->epoch.load():0;
    aurora::BufferActivity activity{};
    if(epoch&&lists&&!s->tracking_fault.load())for(UINT i=0;i<count;++i){ListTag tag{};if(read_tag(lists[i],list_tag,tag)&&tag.epoch==epoch)activity.merge(tag.activity);}
    original_execute(q,count,lists);
    auto* id=record_queue(q);
    if(epoch&&activity.touched&&s->epoch.load()==epoch){Exclusive l(s->evidence_lock);if(s->epoch.load()==epoch)s->evidence.submit(reinterpret_cast<std::uintptr_t>(id),activity);}
}
// Snapshot every buffer at Present. Private tags are tied to the resource lifetime,
// preventing a recycled address or a rebuilt swapchain from reusing stale evidence.
void invalidate_evidence(State& s) noexcept{
    s.epoch.store(0);for(auto& p:s.buffers)p.store(nullptr);
    Exclusive l(s.evidence_lock);s.evidence={};s.tracked_chain=nullptr;s.tracked_count=0;s.evidence_frames=0;s.reported_inference=false;s.reported_conflict=false;s.reported_unsupported=false;
}
bool snapshot_buffers(State& s,IDXGISwapChain3* swap,IUnknown* chain,unsigned count) noexcept{
    if(!count||count>s.buffers.size()||s.tracking_fault.load()){invalidate_evidence(s);return false;}
    std::array<ComPtr<ID3D12Resource>,16> refs{};
    const auto epoch=s.epoch.load();bool unchanged=epoch&&s.tracked_chain==chain&&s.tracked_count==count;
    for(unsigned i=0;i<count;++i){if(FAILED(swap->GetBuffer(i,IID_PPV_ARGS(&refs[i])))){invalidate_evidence(s);return false;}
        ResourceTag tag{};if(s.buffers[i].load()!=refs[i].Get()||!read_tag(refs[i].Get(),resource_tag,tag)||tag.epoch!=epoch||tag.index!=i)unchanged=false;
    }
    if(unchanged)return true;
    invalidate_evidence(s);const auto next=++s.next_epoch;if(!next){s.tracking_fault.store(true);return false;}
    for(unsigned i=0;i<count;++i){ResourceTag tag{next,i,0};if(FAILED(refs[i]->SetPrivateData(resource_tag,sizeof(tag),&tag))){s.tracking_fault.store(true);log("Backbuffer marker failed; inferred rendering disabled");return false;}s.buffers[i].store(refs[i].Get());}
    s.tracked_chain=chain;s.tracked_count=count;s.epoch.store(next);
    char msg[160]{};std::snprintf(msg,sizeof(msg),"Backbuffer observation started: %u buffers; waiting for submitted legacy barriers",count);log(msg);return true;
}
ComPtr<ID3D12CommandQueue> evidence_queue(State& s,IDXGISwapChain3* swap,IUnknown* chain,IUnknown* device,unsigned count){
    if(!snapshot_buffers(s,swap,chain,count))return {};
    std::uintptr_t id{};unsigned streak{};std::uint32_t seen{};bool conflict{},unsupported{};
    const auto index=swap->GetCurrentBackBufferIndex();
    {Exclusive l(s.evidence_lock);id=s.evidence.present(index,count);streak=s.evidence.streak;seen=s.evidence.seen;conflict=s.evidence.conflict;unsupported=s.evidence.unsupported;}
    ++s.evidence_frames;
    if(conflict&&!s.reported_conflict){s.reported_conflict=true;log("Backbuffer barriers observed on conflicting or unknown queues; inference blocked");}
    if(unsupported&&!s.reported_unsupported){s.reported_unsupported=true;log("Unsupported backbuffer barrier observed; inference blocked");}
    if(s.evidence_frames==30||s.evidence_frames==300||s.evidence_frames==1800){char msg[180]{};std::snprintf(msg,sizeof(msg),"Backbuffer evidence: frames=%u streak=%u seen_mask=0x%X conflict=%d unsupported=%d",s.evidence_frames,streak,seen,conflict?1:0,unsupported?1:0);log(msg);}
    if(!id||s.tracking_fault.load())return {};
    ComPtr<ID3D12CommandQueue> q;int priority=0;
    {Exclusive l(s.queues);if(s.overflow)return {};for(size_t i=0;i<s.count;++i){auto& candidate=s.candidates[i];if(reinterpret_cast<std::uintptr_t>(candidate.identity.Get())==id&&candidate.device.Get()==device){q=candidate.queue;break;}}}
    if(q&&!s.reported_inference){s.reported_inference=true;priority=static_cast<int>(q->GetDesc().Priority);char msg[220]{};std::snprintf(msg,sizeof(msg),"Consistent backbuffer evidence: queue=%p priority=%d streak=%u seen_mask=0x%X; inferred, not DXGI-confirmed",static_cast<void*>(q.Get()),priority,streak,seen);log(msg);}
    return q;
}
// Same-device candidates are diagnostic only. Neither submission order nor thread
// identity proves which queue owns presentation.
size_t observed_matches(IUnknown* device){auto& s=*state;Exclusive l(s.queues);return aurora::choose_queue(s.count,s.overflow,[&](size_t i){return s.candidates[i].device.Get()==device;}).matches;}
ComPtr<ID3D12CommandQueue> validated_queue(IUnknown* input,IDXGISwapChain* swap) noexcept {
    ComPtr<ID3D12CommandQueue> q;ComPtr<ID3D12Device> qd,sd;ComPtr<IUnknown> qi,si;
    if(!input||!swap||FAILED(input->QueryInterface(IID_PPV_ARGS(&q)))||q->GetDesc().Type!=D3D12_COMMAND_LIST_TYPE_DIRECT||FAILED(q->GetDevice(IID_PPV_ARGS(&qd)))||FAILED(swap->GetDevice(IID_PPV_ARGS(&sd)))||FAILED(qd.As(&qi))||FAILED(sd.As(&si))||qi.Get()!=si.Get())return {};
    return q;
}
void publish_binding(IDXGISwapChain* swap,ID3D12CommandQueue* q) noexcept {
    // DXGI manages the queue's COM reference for exactly the swapchain lifetime.
    auto hr=q?swap->SetPrivateDataInterface(queue_binding,q):swap->SetPrivateData(queue_binding,0,nullptr);
    if(FAILED(hr)&&(!q&&hr==DXGI_ERROR_NOT_FOUND))return;
    if(FAILED(hr)){binding_error.store(true);log_hr("Queue binding update failed; rendering disabled",hr);}
}
ComPtr<ID3D12CommandQueue> explicit_queue(IDXGISwapChain* swap) noexcept {
    IUnknown* raw=nullptr;UINT bytes=sizeof(raw);
    auto hr=swap->GetPrivateData(queue_binding,&bytes,&raw);
    if(FAILED(hr)||!raw)return {};
    ComPtr<IUnknown> ref;ref.Attach(raw);
    if(bytes!=sizeof(raw))return {}; // GetPrivateData supplies an owned COM reference.
    return validated_queue(ref.Get(),swap);
}
HRESULT STDMETHODCALLTYPE create_hwnd_hook(IDXGIFactory2* factory,IUnknown* input,HWND hwnd,const DXGI_SWAP_CHAIN_DESC1* desc,const DXGI_SWAP_CHAIN_FULLSCREEN_DESC* fullscreen,IDXGIOutput* output,IDXGISwapChain1** result){
    if(!stopping&&hwnd==game_window.load())log("Target CreateSwapChainForHwnd entered");
    auto hr=original_create_hwnd(factory,input,hwnd,desc,fullscreen,output,result);
    if(SUCCEEDED(hr)&&!stopping&&hwnd==game_window.load()&&result&&*result){
        auto q=validated_queue(input,*result);
        if(q){publish_binding(*result,q.Get());if(!binding_error.load())log("Exact presentation queue supplied by CreateSwapChainForHwnd");}
        else log("CreateSwapChainForHwnd queue not validated; no binding");
    }
    return hr;
}
struct ResizeGuard {ResizeGuard(){active_resizes.fetch_add(1);}~ResizeGuard(){active_resizes.fetch_sub(1);}};
HRESULT STDMETHODCALLTYPE resize1_hook(IDXGISwapChain3* swap,UINT count,UINT w,UINT h,DXGI_FORMAT format,UINT flags,const UINT* masks,IUnknown* const* queues){
    HWND hwnd{};
    if(stopping||!state||FAILED(swap->GetHwnd(&hwnd))||hwnd!=game_window.load())return original_resize1(swap,count,w,h,format,flags,masks,queues);
    log("Target ResizeBuffers1 entered");
    ResizeGuard busy; // Pause overlay frames, never hold graphics lock across DXGI.
    // A nested resize within our Present callback must not reacquire a nonrecursive lock.
    if(in_present){binding_error.store(true);log("Nested ResizeBuffers1; rendering disabled");return original_resize1(swap,count,w,h,format,flags,masks,queues);}
    {Exclusive l(state->graphics);invalidate_evidence(*state);publish_binding(swap,nullptr);}
    auto hr=original_resize1(swap,count,w,h,format,flags,masks,queues);
    if(FAILED(hr)){log_hr("ResizeBuffers1 failed; queue binding cleared",hr);return hr;}
    // Zero count preserves buffer count, but do not infer a caller array length.
    DXGI_SWAP_CHAIN_DESC1 actual{};
    if(FAILED(swap->GetDesc1(&actual))||!queues||!count||count>16||count!=actual.BufferCount){state->tracking_fault.store(true);log("ResizeBuffers1 supplied no usable queue array; inference blocked");return hr;}
    ComPtr<ID3D12CommandQueue> first;ComPtr<IUnknown> first_id;
    bool same=aurora::all_buffers_share_queue(actual.BufferCount,[&](size_t i)->const void*{
        auto q=validated_queue(queues[i],swap);ComPtr<IUnknown> id;
        if(!q||FAILED(q.As(&id)))return nullptr;
        if(!i){first=q;first_id=id;}
        return id.Get();
    });
    if(same&&first){publish_binding(swap,first.Get());if(!binding_error.load())log("Exact presentation queue supplied by ResizeBuffers1 (all buffers agree)");}
    else {state->tracking_fault.store(true);log("ResizeBuffers1 queues differ or are invalid; inference blocked");}
    return hr;
}
struct TryLock{SRWLOCK& lock;bool held;explicit TryLock(SRWLOCK& l):lock(l),held(TryAcquireSRWLockExclusive(&lock)!=FALSE){}~TryLock(){if(held)ReleaseSRWLockExclusive(&lock);}};
struct ComScope{HRESULT hr=CoInitializeEx(nullptr,COINIT_MULTITHREADED);~ComScope(){if(SUCCEEDED(hr))CoUninitialize();}};
void frame(IDXGISwapChain* base,UINT flags) noexcept {
    if(!state||(flags&(DXGI_PRESENT_TEST|DXGI_PRESENT_DO_NOT_WAIT)))return;
    auto& s=*state;TryLock guard(s.graphics);if(!guard.held)return;
    // Explicit stop is serviced only by the render owner. Hooks remain inert and
    // the module stays pinned until process exit; no unsafe asynchronous unload.
    if(stopping){if(!s.owner||s.owner==GetCurrentThreadId()){s.ui.reset();s.scripts.reset();s.gfx.reset();s.attached_queue.Reset();s.swap_identity.Reset();phase.store(7);}return;}
    if(s.failed||binding_error.load()||active_resizes.load())return;
    const HWND wanted=game_window.load();if(!wanted||!IsWindow(wanted)||!IsWindowVisible(wanted)||IsIconic(wanted))return;
    ComPtr<IDXGISwapChain3> swap;HWND hwnd{};if(FAILED(base->QueryInterface(IID_PPV_ARGS(&swap)))||FAILED(swap->GetHwnd(&hwnd))||hwnd!=wanted)return;
    if(!log_first_present.exchange(true))log("Americas Present reached (independent DLL)");
    if(selected==Mode::Present)return;
    if(s.owner&&s.owner!=GetCurrentThreadId())return;
    DXGI_SWAP_CHAIN_DESC1 desc{};if(FAILED(swap->GetDesc1(&desc))||desc.Width<640||desc.Height<360||desc.SampleDesc.Count!=1)return;
    ComPtr<ID3D12Device> d;ComPtr<IUnknown> id,chain;if(FAILED(swap->GetDevice(IID_PPV_ARGS(&d)))||FAILED(d.As(&id))||FAILED(swap.As(&chain)))return;
    auto q=explicit_queue(swap.Get());const bool exact=static_cast<bool>(q);
    if(exact){if(s.epoch.load())invalidate_evidence(s);if(!log_capture.exchange(true)){phase.store(3);log("Verified explicit presentation queue; candidate guessing disabled");}}
    else{
        const auto matches=observed_matches(id.Get());if(matches>1&&!log_ambiguous.exchange(true))log("Multiple same-device direct queues; testing backbuffer activity instead of priority");
        if(!log_missing.exchange(true))log("No explicit queue association; observing backbuffer barriers");
        q=evidence_queue(s,swap.Get(),chain.Get(),id.Get(),desc.BufferCount);
        if(!q)return;
        if(!log_capture.exchange(true)){phase.store(3);log("Backbuffer capture ready; inferred association only");}
        if(selected!=Mode::Capture&&!allow_inferred){static bool warned=false;if(!warned){warned=true;log("Inferred queue rendering requires allow_inferred_queue.txt = yes; rendering disabled");}return;}
    }
    if(selected==Mode::Capture)return;
    if(GetForegroundWindow()!=hwnd)return;
    if(desc.Format!=DXGI_FORMAT_R8G8B8A8_UNORM&&desc.Format!=DXGI_FORMAT_B8G8R8A8_UNORM)return;
    if(s.gfx&&(s.swap_identity.Get()!=chain.Get()||s.attached_queue.Get()!=q.Get()||s.format!=desc.Format)){s.failed=true;phase.store(6);log("Swapchain/queue/format changed; restart required");return;}
    try{ComScope com;
        if(!s.gfx){s.owner=GetCurrentThreadId();s.format=desc.Format;s.swap_identity=chain;s.attached_queue=q;
            log("Independent ImGui/DX12 attachment entered");s.gfx=std::make_unique<aurora::Dx12>();s.gfx->attach(hwnd,q.Get(),desc.Format);phase.store(4);log("Independent attachment completed");}
        if(selected==Mode::Attach)return;
        if((selected==Mode::Menu||selected==Mode::Overlay)&&!s.ui){auto p=root();std::filesystem::create_directories(p/L"assets");if(selected==Mode::Overlay)s.scripts=std::make_unique<aurora::Scripts>(p/L"scripts",&aurora::game_bridge());s.ui=std::make_unique<aurora::Dashboard>(*s.gfx,s.scripts.get(),p/L"assets",true);log("Independent dashboard ready; F7 opens AuroraVI");}
        s.gfx->frame_overlay(hwnd,desc.Width,desc.Height,(GetAsyncKeyState(VK_F7)&0x8000)!=0,s.ui&&s.ui->visible());
        if(selected==Mode::Label){auto* draw=ImGui::GetForegroundDrawList();draw->AddRectFilled({24,24},{340,66},IM_COL32(16,16,24,230),4.0f);draw->AddText({36,35},IM_COL32(174,139,255,255),"AuroraVI Independent DLL");}
        else if(s.ui){s.ui->draw();ImGui::GetIO().MouseDrawCursor=s.ui->visible();}
        s.gfx->render_overlay(swap.Get());if(phase.exchange(5)!=5)log("Independent first frame completed");
    }catch(const std::exception& e){s.failed=true;phase.store(6);log(e.what());}catch(...){s.failed=true;phase.store(6);log("Independent renderer disabled after exception");}
}
HRESULT STDMETHODCALLTYPE present_hook(IDXGISwapChain* p,UINT sync,UINT flags){if(in_present)return original_present(p,sync,flags);PresentGuard g;frame(p,flags);auto hr=original_present(p,sync,flags);static std::atomic_bool reported=false;if(log_first_present.load()&&!reported.exchange(true))log_hr("Independent Present returned",hr);return hr;}
HRESULT STDMETHODCALLTYPE present1_hook(IDXGISwapChain1* p,UINT sync,UINT flags,const DXGI_PRESENT_PARAMETERS* params){if(in_present)return original_present1(p,sync,flags,params);PresentGuard g;frame(p,flags);auto hr=original_present1(p,sync,flags,params);static std::atomic_bool reported=false;if(log_first_present.load()&&!reported.exchange(true))log_hr("Independent Present1 returned",hr);return hr;}
// Discover documented COM methods on our own temporary D3D12 objects. This is
// intentionally experimental: wrappers may use a different implementation.
struct HookTargets {void* present{};void* present1{};void* execute{};void* create_hwnd{};void* resize1{};void* reset{};void* barrier{};};
void** vtable(void* p){return *reinterpret_cast<void***>(p);}
bool get_targets(HookTargets& t){ComPtr<IDXGIFactory2> f;ComPtr<ID3D12Device> d;ComPtr<ID3D12CommandQueue> q;ComPtr<IDXGISwapChain1> swap;
    if(FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&f)))||FAILED(D3D12CreateDevice(nullptr,D3D_FEATURE_LEVEL_11_0,IID_PPV_ARGS(&d))))return false;
    D3D12_COMMAND_QUEUE_DESC qd{};qd.Type=D3D12_COMMAND_LIST_TYPE_DIRECT;if(FAILED(d->CreateCommandQueue(&qd,IID_PPV_ARGS(&q))))return false;
    ComPtr<ID3D12CommandAllocator> allocator;ComPtr<ID3D12GraphicsCommandList> list;
    if(selected>=Mode::Capture&&SUCCEEDED(d->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,IID_PPV_ARGS(&allocator)))&&SUCCEEDED(d->CreateCommandList(0,D3D12_COMMAND_LIST_TYPE_DIRECT,allocator.Get(),nullptr,IID_PPV_ARGS(&list)))){
        t.reset=vtable(list.Get())[10];t.barrier=vtable(list.Get())[26];list->Close();
    }
    HWND w=CreateWindowExW(0,L"STATIC",L"AuroraVI graphics probe",WS_POPUP,0,0,8,8,nullptr,nullptr,nullptr,nullptr);if(!w)return false;
    DXGI_SWAP_CHAIN_DESC1 sd{};sd.Width=8;sd.Height=8;sd.Format=DXGI_FORMAT_R8G8B8A8_UNORM;sd.SampleDesc.Count=1;sd.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;sd.BufferCount=2;sd.SwapEffect=DXGI_SWAP_EFFECT_FLIP_DISCARD;
    auto hr=f->CreateSwapChainForHwnd(q.Get(),w,&sd,nullptr,nullptr,&swap);
    if(SUCCEEDED(hr)){t.present=vtable(swap.Get())[8];t.present1=vtable(swap.Get())[22];t.execute=vtable(q.Get())[10];t.create_hwnd=vtable(f.Get())[15];ComPtr<IDXGISwapChain3> swap3;if(SUCCEEDED(swap.As(&swap3)))t.resize1=vtable(swap3.Get())[39];}
    swap.Reset();DestroyWindow(w);return SUCCEEDED(hr)&&t.present&&t.execute;}
bool install_hooks(){HookTargets t{};if(!get_targets(t)){log("Temporary DX12 method probe failed");return false;}
    if(MH_Initialize()!=MH_OK){log("MinHook initialisation refused");return false;}
    std::vector<void*> created;created.reserve(7);
    auto add=[&](void* address,void* detour,void** original){if(!address||MH_CreateHook(address,detour,original)!=MH_OK)return false;created.push_back(address);return true;};
    bool ok=add(t.present,reinterpret_cast<void*>(&present_hook),reinterpret_cast<void**>(&original_present));
    if(ok&&t.present1&&t.present1!=t.present)ok=add(t.present1,reinterpret_cast<void*>(&present1_hook),reinterpret_cast<void**>(&original_present1));
    if(ok&&selected>=Mode::Capture){
        ok=add(t.execute,reinterpret_cast<void*>(&execute_hook),reinterpret_cast<void**>(&original_execute));
        if(ok)ok=add(t.create_hwnd,reinterpret_cast<void*>(&create_hwnd_hook),reinterpret_cast<void**>(&original_create_hwnd));
        if(ok)ok=add(t.resize1,reinterpret_cast<void*>(&resize1_hook),reinterpret_cast<void**>(&original_resize1));
        if(ok)log("Explicit queue-association hooks prepared (creation / ResizeBuffers1)");
        if(ok)ok=add(t.reset,reinterpret_cast<void*>(&reset_hook),reinterpret_cast<void**>(&original_reset));
        if(ok)ok=add(t.barrier,reinterpret_cast<void*>(&barrier_hook),reinterpret_cast<void**>(&original_barrier));
        if(ok)log("Backbuffer observation hooks prepared (legacy ResourceBarrier / Reset / ExecuteCommandLists)");
    }
    // Publish all trampolines before enabling any callback. Pin before doing so;
    // callbacks may race stop requests, and unloading their code is not safe.
    HMODULE pinned{};if(ok)ok=GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,reinterpret_cast<LPCWSTR>(&self),&pinned)!=FALSE;
    if(ok){for(auto a:created)if(MH_QueueEnableHook(a)!=MH_OK){ok=false;break;}if(ok)ok=MH_ApplyQueued()==MH_OK;}
    if(!ok){stopping.store(true);for(auto a:created)MH_DisableHook(a); // keep trampolines allocated if a callback may be in flight
        log("Hook installation failed; rendering disabled");return false;}
    return true;}
DWORD WINAPI startup(void*) noexcept {try{
    // An independent worker, not DllMain, owns discovery and graphics probing.
    if(!game_process()){log("Independent host skipped: not darner.exe");return 0;}
    HMODULE pin{};if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,reinterpret_cast<LPCWSTR>(&self),&pin))return 1;
    selected=read_mode();{std::ifstream f(root()/L"allow_inferred_queue.txt");std::string value;f>>value;allow_inferred=value=="yes";}log("AuroraVI 0.3.4 backbuffer evidence; static CRT; no DXGI proxy");log(mode_name());phase.store(1);
    HWND w{};while(!stopping&&!w){EnumWindows(find_window,reinterpret_cast<LPARAM>(&w));if(!w)Sleep(250);}if(stopping){phase.store(7);return 0;}
    game_window.store(w);log("Visible Americas window confirmed by worker");
    if(selected==Mode::Observe){phase.store(2);log("Observation complete; no graphics hooks installed");return 0;}
    if(stopping){phase.store(7);return 0;}state=new State;phase.store(2);if(!install_hooks()){phase.store(6);return 1;}log("Independent graphics hooks installed");
    if(selected==Mode::Overlay&&!stopping){std::ifstream f(root()/L"game_mode.txt");std::string requested="off";if(f>>requested)aurora::initialise_game_bridge(requested.c_str(),log);}
    return 0;
}catch(const std::exception& e){log(e.what());phase.store(6);return 1;}catch(...){log("Independent startup failed");phase.store(6);return 1;}}
}
extern "C" __declspec(dllexport) unsigned WINAPI AuroraVI_Status() noexcept{return phase.load();}
extern "C" __declspec(dllexport) void WINAPI AuroraVI_Stop() noexcept{stopping.store(true);}
// Static CRT requires thread notifications. Never wait for the worker in DllMain.
BOOL WINAPI DllMain(HINSTANCE module,DWORD reason,LPVOID){if(reason==DLL_PROCESS_ATTACH){self=module;if(HANDLE t=CreateThread(nullptr,0,startup,nullptr,0,nullptr))CloseHandle(t);}return TRUE;}
