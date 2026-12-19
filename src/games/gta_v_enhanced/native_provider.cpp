#include "games/gta_v_enhanced/entry.hpp"
#include "games/gta_v_enhanced/native_map.hpp"
#include "core/host_profile.hpp"
#include "games/gta_v_enhanced/retry.hpp"
#include <Windows.h>
#include <MinHook.h>
#include <intrin.h>
#include <algorithm>
#include <atomic>
#include <cstring>
#include <cstdio>
#include "games/gta_v_enhanced/script_patches.hpp"
#include "games/gta_v_enhanced/story_patches.hpp"
#include <cwchar>
#include <iterator>

namespace aurora {
namespace {
using namespace enhanced;
Backend bridge;


struct Program { unsigned char before_count[0x2c]; uint32_t count; unsigned char pad[0x10]; uint64_t* entries; unsigned char tail[0x38]; };
static_assert(sizeof(Program)==0x80 && offsetof(Program,entries)==0x40);
using InitTables=void(*)(Program*);
using VmFn=int(*)(uint64_t*,uint64_t**,void*,void*);
std::atomic_bool running{false}, poisoned{false}, vm_seen{false}, story_seen{false};
Retry retry;
const char* last_sample_status=nullptr;
std::atomic_flag callback_busy=ATOMIC_FLAG_INIT;
std::mutex install_mutex;
InitTables init_tables=nullptr;
VmFn original_vm=nullptr;
void* vm_target=nullptr;
void (*logger)(const char*) noexcept=nullptr;
uintptr_t image_base=0, text_begin=0,text_end=0;
bool cached=false;
void report(const char* s) noexcept { if(logger)logger(s); }

template<class T> bool read_at(uintptr_t address,T& v) noexcept {
    SIZE_T got=0;return address && ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<const void*>(address),&v,sizeof(v),&got)&&got==sizeof(v);
}
bool readable_range(uintptr_t address, size_t size) noexcept {
    if (!address || !size || address > UINTPTR_MAX - size) return false;
    auto current = address;
    const auto end = address + size;
    while (current < end) {
        MEMORY_BASIC_INFORMATION info{};
        if (VirtualQuery(reinterpret_cast<const void*>(current), &info, sizeof(info)) != sizeof(info) || info.State != MEM_COMMIT || (info.Protect & (PAGE_GUARD | PAGE_NOACCESS))) return false;
        const auto protection = info.Protect & 0xff;
        if (protection != PAGE_READONLY && protection != PAGE_READWRITE && protection != PAGE_WRITECOPY && protection != PAGE_EXECUTE_READ && protection != PAGE_EXECUTE_READWRITE && protection != PAGE_EXECUTE_WRITECOPY) return false;
        const auto region_end = reinterpret_cast<uintptr_t>(info.BaseAddress) + info.RegionSize;
        if (region_end <= current) return false;
        current = region_end < end ? region_end : end;
    }
    return true;
}
bool writable_range(uintptr_t address, size_t size) noexcept {
    if (!address || !size || address > UINTPTR_MAX - size) return false;
    auto current = address;
    const auto end = address + size;
    while (current < end) {
        MEMORY_BASIC_INFORMATION info{};
        if (VirtualQuery(reinterpret_cast<const void*>(current), &info, sizeof(info)) != sizeof(info) || info.State != MEM_COMMIT || (info.Protect & (PAGE_GUARD | PAGE_NOACCESS))) return false;
        const auto protection = info.Protect & 0xff;
        if (protection != PAGE_READWRITE && protection != PAGE_WRITECOPY && protection != PAGE_EXECUTE_READWRITE && protection != PAGE_EXECUTE_WRITECOPY) return false;
        const auto region_end = reinterpret_cast<uintptr_t>(info.BaseAddress) + info.RegionSize;
        if (region_end <= current) return false;
        current = region_end < end ? region_end : end;
    }
    return true;
}
bool script_program_view(void* program, enhanced::script::ProgramView& view) noexcept {
    const auto base = reinterpret_cast<uintptr_t>(program);
    uint8_t** blocks = nullptr;
    uint32_t code_size = 0;
    uint32_t script_hash = 0;
    if (!base || !read_at(base + 0x10, blocks) || !read_at(base + 0x1c, code_size) || !read_at(base + 0x58, script_hash)) return false;
    if (!blocks || !code_size || code_size > 0x200000 || !script_hash) return false;
    const auto page_count = (code_size + 0x3fff) / 0x4000;
    if (!page_count || page_count > 128 || !readable_range(reinterpret_cast<uintptr_t>(blocks), page_count * sizeof(uint8_t*)) || !writable_range(base + 0x10, sizeof(uint8_t**))) return false;
    for (uint32_t i = 0; i < page_count; ++i) {
        uint8_t* page = nullptr;
        if (!read_at(reinterpret_cast<uintptr_t>(blocks) + i * sizeof(uint8_t*), page) || !page) return false;
        const auto page_bytes = std::min<uint32_t>(0x4000, code_size - i * 0x4000);
        if (!readable_range(reinterpret_cast<uintptr_t>(page), page_bytes)) return false;
    }
    view = {script_hash, code_size, reinterpret_cast<uint8_t***>(base + 0x10), program};
    return true;
}

bool executable(uintptr_t p) noexcept {
    MEMORY_BASIC_INFORMATION m{};
    return p>=text_begin&&p<text_end&&VirtualQuery(reinterpret_cast<void*>(p),&m,sizeof(m))==sizeof(m)&&m.State==MEM_COMMIT&&!(m.Protect&PAGE_GUARD)&&((m.Protect&0xff)==PAGE_EXECUTE_READ||(m.Protect&0xff)==PAGE_EXECUTE_READWRITE||(m.Protect&0xff)==PAGE_EXECUTE_WRITECOPY||(m.Protect&0xff)==PAGE_EXECUTE);
}
bool is_function_start(uintptr_t p) noexcept {
    DWORD64 base=0;auto* info=RtlLookupFunctionEntry(p,&base,nullptr);
    return info&&base==image_base&&p==base+info->BeginAddress;
}


uintptr_t locate(const unsigned char* bytes,size_t n,size_t offset) noexcept {
    uintptr_t match=0;
    if(text_end-text_begin<n+offset)return 0;
    for(auto p=text_begin+offset;p<=text_end-n;++p){
        if(std::memcmp(reinterpret_cast<void*>(p),bytes,n)!=0)continue;
        const auto candidate=p-offset;
        if(!executable(candidate)||!is_function_start(candidate))continue;
        if(match)return 0;match=candidate;
    }
    return match;
}
bool find_image() noexcept {
    wchar_t path[32768]{};const auto n=GetModuleFileNameW(nullptr,path,DWORD(std::size(path)));
    if(!n||n>=std::size(path))return false;
    const auto* basename=std::wcsrchr(path,L'\\');basename=basename?basename+1:path;
    if(!host_profile::matches_process(GameTarget::GtaVEnhanced,basename))return false;
    image_base=reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    IMAGE_DOS_HEADER dos{};IMAGE_NT_HEADERS64 nt{};
    if(!read_at(image_base,dos)||dos.e_magic!=IMAGE_DOS_SIGNATURE||dos.e_lfanew<=0||dos.e_lfanew>0x100000||!read_at(image_base+dos.e_lfanew,nt)||nt.Signature!=IMAGE_NT_SIGNATURE||nt.FileHeader.Machine!=IMAGE_FILE_MACHINE_AMD64||nt.OptionalHeader.Magic!=IMAGE_NT_OPTIONAL_HDR64_MAGIC||nt.FileHeader.NumberOfSections>96)return false;
    auto sect=image_base+dos.e_lfanew+offsetof(IMAGE_NT_HEADERS64,OptionalHeader)+nt.FileHeader.SizeOfOptionalHeader;
    for(unsigned i=0;i<nt.FileHeader.NumberOfSections;++i){
        IMAGE_SECTION_HEADER sh{};if(!read_at(sect+i*sizeof(sh),sh))return false;
        if(std::memcmp(sh.Name,".text\0",6)||!(sh.Characteristics&IMAGE_SCN_MEM_EXECUTE))continue;
        if(!sh.Misc.VirtualSize||uint64_t(sh.VirtualAddress)+sh.Misc.VirtualSize>nt.OptionalHeader.SizeOfImage)return false;
        text_begin=image_base+sh.VirtualAddress;text_end=text_begin+sh.Misc.VirtualSize;

        for(auto p=text_begin;p<text_end;){MEMORY_BASIC_INFORMATION m{};if(!VirtualQuery(reinterpret_cast<void*>(p),&m,sizeof(m))||!executable(p)||(m.Protect&0xff)==PAGE_EXECUTE)return false;const auto end=reinterpret_cast<uintptr_t>(m.BaseAddress)+m.RegionSize;if(end<=p)return false;p=end;}
        return true;
    }return false;
}

bool initialise_table(Program* p) noexcept { __try {init_tables(p);return true;} __except(EXCEPTION_EXECUTE_HANDLER){return false;} }
bool guarded_dispatch(NativeFn fn,ScriptCallContext* ctx) noexcept { __try {fn(ctx);return true;} __except(EXCEPTION_EXECUTE_HANDLER){return false;} }
enum class CacheResult { Ready, Unresolved, Fault };
CacheResult cache_handlers() noexcept {


    NativeTable::seed();
    Program program{};program.count=static_cast<uint32_t>(NativeTable::size());program.entries=NativeTable::data();
    if(!initialise_table(&program))return CacheResult::Fault;
    const auto table=NativeTable::classify(executable);
    char message[256]{};
    std::snprintf(message,sizeof(message),
        "Enhanced: native table: total=%zu usable=%zu rejected=%zu shared=%zu",
        table.total,table.usable,table.rejected,table.shared);
    report(message);
    std::snprintf(message,sizeof(message),
        "Enhanced: bundled backend natives usable: %zu of %zu (informational)",
        reference_usable(),std::size(native_mappings));
    report(message);
    if(table.usable==0){
        report("Enhanced: handler validation: no usable handlers after table initialization");
        return CacheResult::Unresolved;
    }
    cached=true;return CacheResult::Ready;
}
class Port final:public NativePort {
public:
    uint64_t registered_count() const noexcept override { return cached&&!poisoned?NativeTable::usable_count():0; }
    bool player_native_available(uint64_t h) const noexcept override { if(!cached||poisoned)return false;auto i=native_index(h);return i&&NativeTable::usable(*i); }
    std::optional<black_hole::Vec3> black_hole_hit(int handle) noexcept override {
        if(!black_hole_ready())return {};
        int32_t hit=0,entity=0;ScrVector at{},normal{};
        const auto r=NativeInvoker::call<4933,int,true>(handle,&hit,&at,&normal,&entity);
        if(!r&&r.error==native::Error::backend_fault)poisoned=true;
        if(!r||r.value!=2||!hit)return {};
        const black_hole::Vec3 result{at.x,at.y,at.z};
        return black_hole::finite(result)?std::optional<black_hole::Vec3>{result}:std::nullopt;
    }
    auto_drive::Capabilities auto_drive_caps() const noexcept override {
        if(!(cached&&!poisoned))return {};
        return v_auto_drive::capabilities([](uint64_t h){auto i=native_index(h);return i&&NativeTable::usable(*i);});
    }
    std::optional<auto_drive::Point> auto_drive_node(auto_drive::Point p) noexcept override {
        if(!auto_drive_caps().destination)return {};
        ScrVector at{};float heading=0.f;
        const auto r=NativeInvoker::call<3885,int,true>(p[0],p[1],p[2],&at,&heading,1,3.f,0.f);
        if(!r&&r.error==native::Error::backend_fault)poisoned=true;
        if(!r||!r.value)return {};
        auto_drive::Point result{at.x,at.y,at.z};
        return auto_drive::valid_point(result)?std::optional<auto_drive::Point>{result}:std::nullopt;
    }
    bool black_hole_ready() const noexcept override {
        if(!(cached&&!poisoned)) return false;
        for(auto h:v_black_hole::required){if(h==v_black_hole::h::explode||h==v_black_hole::h::entity_model||h==v_black_hole::h::static_entity||h==v_black_hole::h::set_health||h==v_black_hole::h::set_engine||h==v_black_hole::h::attached_to||h==v_black_hole::h::ped_vehicle||h==v_black_hole::h::project||h==v_black_hole::h::closest_object||h==v_black_hole::h::last_vehicle||h==v_black_hole::h::vehicle_blip)continue;const auto i=native_index(h);if(!i||!NativeTable::usable(*i))return false;}
        return true;
    }
    std::optional<Cells> invoke(uint64_t h,std::initializer_list<uint64_t> a,unsigned cells) noexcept override {
        if(poisoned||!cached||a.size()>16||cells<1||cells>3)return {};
        const auto index=native_index(h);
        if(!index)return {};
        uint64_t result[10]{};
        const auto error=NativeInvoker::call_cells(*index,std::span<const uint64_t>(a.begin(),a.size()),result);
        if(error==native::Error::backend_fault){poisoned=true;return {};}
        if(error!=native::Error::ok)return {};
        return Cells{result[0],result[1],result[2]};
    }
};
constexpr uint32_t joaat(const char* s) noexcept {uint32_t h=0;while(*s){h+=static_cast<unsigned char>(*s++);h+=h<<10;h^=h>>6;}h+=h<<3;h^=h>>11;h+=h<<15;return h;}


bool story_context(void* program,void* ctx) noexcept {
    const auto p=reinterpret_cast<uintptr_t>(program), c=reinterpret_cast<uintptr_t>(ctx);
    uint32_t hash=0,id=0,thread_hash=0;uintptr_t tls_array=0,tls=0,thread=0;uint8_t active=0;
    if(!p||!c||!read_at(p+0x58,hash)||hash!=joaat("main_persistent")||!read_at(c,id)||!id)return false;
    tls_array=__readgsqword(0x58);
    return read_at(tls_array,tls)&&tls&&read_at(tls+0x7a0,thread)&&thread&&read_at(tls+0x7a8,active)&&active==1&&thread+8==c&&read_at(thread+0x150,thread_hash)&&thread_hash==hash;
}
void terminal_fault(const char* reason) noexcept {
    poisoned=true;retry.fault();bridge.stop(reason);report(reason);
}
DWORD GuardedCall1(uint64_t* stack,uint64_t** globals,void* program,void* ctx, uint64_t patch_token, auto& patch_manager)
{
    int result = 0;
    __try {
        result = original_vm(stack,globals,program,ctx);
    } 
    __finally {
        if (patch_token) patch_manager.on_vm_leave(patch_token);
    }
    return result;
}
int vm_hook(uint64_t* stack,uint64_t** globals,void* program,void* ctx) {
    if(running&&!poisoned){
        if(!vm_seen.exchange(true))report("Enhanced: first VM callback observed; waiting for validated script context");
        if(story_context(program,ctx)&&!callback_busy.test_and_set(std::memory_order_acquire)){
            if(running&&!poisoned){
                if(!story_seen.exchange(true))report("Enhanced: first validated main_persistent context");
                const auto now=Retry::Clock::now();
                if(retry.due(now)){
                    if(!cached){
                        switch(cache_handlers()){
                        case CacheResult::Ready:
                            report("Enhanced: native handlers validated; sampling player");break;
                        case CacheResult::Unresolved:
                            if(retry.unresolved_table(now)){
                                bridge.waiting("Enhanced handler validation unresolved; retrying in 1s");
                                report("Enhanced: handler validation unsuccessful; bounded retry scheduled");
                            }else terminal_fault("Enhanced: handler validation retry limit reached; restart required");
                            break;
                        case CacheResult::Fault:
                            terminal_fault("Enhanced: native table initialization exception; restart required");break;
                        }
                    }
                    if(cached&&!poisoned){
                        Port port;
                        {NativeInvoker::Scope window;if(window.active())bridge.tick(port);}
                        if(NativeInvoker::faulted())poisoned=true;
                        if(poisoned)terminal_fault("Enhanced: native invocation fault or unsupported vector result; restart required");
                        else {
                            const auto sampled=bridge.snapshot();
                            if(!last_sample_status||std::strcmp(last_sample_status,sampled.status)!=0){report(sampled.status);last_sample_status=sampled.status;}
                            if(sampled.player_valid)retry.ready();else retry.defer(now);
                        }
                    }
                }
            }
            callback_busy.clear(std::memory_order_release);
        }
    }
    std::uint64_t patch_token = 0;
    auto& patch_manager = enhanced::script::manager();
    if (running && cached && !poisoned && patch_manager.has_enabled_patches()) {
        enhanced::script::ProgramView view{};
        uint32_t script_hash = 0;
        if (read_at(reinterpret_cast<uintptr_t>(program) + 0x58, script_hash) && patch_manager.has_enabled_patch_for(script_hash) && script_program_view(program, view)) patch_token = patch_manager.on_vm_enter(view);
    }
    DWORD result = GuardedCall1(stack,globals,program,ctx, patch_token, patch_manager);
    return result;
}
}
GamePort& enhanced_game_bridge() noexcept {return bridge;}
void initialise_enhanced_game_bridge(const char* mode,void (*log)(const char*) noexcept) noexcept {
    std::lock_guard lock(install_mutex);logger=log;
    if(vm_target||running||poisoned)return;
    const auto selected=parse_mode(mode?mode:"off");
    if(selected==Mode::Off){bridge.start(false,selected,"Enhanced disabled; configure game_mode.txt to enable experimental native probe");report("Enhanced: disabled by configuration; no native calls");return;}
    if(!find_image()){bridge.start(false,selected,"Enhanced image validation failed");report("Enhanced: executable validation failed");return;}
    constexpr unsigned char init_sig[]={0xeb,0x2a,0x0f,0x1f,0x40,0x00,0x48,0x8b,0x54,0x17,0x10};
    constexpr unsigned char vm_sig[]={0x49,0x63,0x41,0x1c};
    const auto init=locate(init_sig,sizeof(init_sig),0x2a),vm=locate(vm_sig,sizeof(vm_sig),0x24);
    if(!init||!vm||init==vm){bridge.start(false,selected,"Enhanced signatures missing or ambiguous; UI/SDK only");report("Enhanced: no unique unwind-validated native table / VM pair");return;}
    init_tables=reinterpret_cast<InitTables>(init);
    NativeInvoker::set_dispatch(&guarded_dispatch);
    const auto mh=MH_Initialize();
    if(mh!=MH_OK&&mh!=MH_ERROR_ALREADY_INITIALIZED){bridge.start(false,selected,"Enhanced hook initialization failed");report("Enhanced: hook initialization failed");return;}
    auto target=reinterpret_cast<void*>(vm);
    if(MH_CreateHook(target,reinterpret_cast<void*>(&vm_hook),reinterpret_cast<void**>(&original_vm))!=MH_OK){bridge.start(false,selected,"Enhanced VM hook creation failed");report("Enhanced: VM hook creation failed");return;}
    bridge.start(true,selected);running=true;
    if(MH_EnableHook(target)!=MH_OK){running=false;bridge.start(false,selected,"Enhanced VM hook activation failed");report("Enhanced: VM hook activation failed");MH_RemoveHook(target);return;}
    enhanced::story_patches::register_all();vm_target=target;report("Enhanced: experimental native provider installed; waiting for verified main_persistent context");
}
void stop_enhanced_game_bridge() noexcept {
    running=false;bridge.stop();


}
}
