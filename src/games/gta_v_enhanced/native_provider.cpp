#include "games/gta_v_enhanced/entry.hpp"
#include "games/gta_v_enhanced/native_map.hpp"
#include "host_profile.hpp"
#include "games/gta_v_enhanced/retry.hpp"
#include <Windows.h>
#include <MinHook.h>
#include <intrin.h>
#include <atomic>
#include <cstring>
#include <cstdio>
#include "games/gta_v_enhanced/validation_summary.hpp"
#include <cwchar>
#include <iterator>

namespace aurora {
namespace {
using namespace enhanced;
Backend bridge;
// Call context, handler table and typed dispatch: games/gta_v_enhanced/native_invoker.hpp
// Program layout: https://github.com/YimMenu/YimMenuV2/blob/enhanced/src/types/script/scrProgram.hpp
struct Program { unsigned char before_count[0x2c]; uint32_t count; unsigned char pad[0x10]; uint64_t* entries; unsigned char tail[0x38]; };
static_assert(sizeof(Program)==0x80 && offsetof(Program,entries)==0x40);
using InitTables=void(*)(Program*);
using VmFn=int(*)(uint64_t*,uint64_t**,void*,void*);
constexpr auto allowed_count=std::size(native_mappings);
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
// ReadProcessMemory avoids dereferencing an unvalidated script/TLS pointer.
template<class T> bool read_at(uintptr_t address,T& v) noexcept {
    SIZE_T got=0;return address && ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<const void*>(address),&v,sizeof(v),&got)&&got==sizeof(v);
}
bool executable(uintptr_t p) noexcept {
    MEMORY_BASIC_INFORMATION m{};
    return p>=text_begin&&p<text_end&&VirtualQuery(reinterpret_cast<void*>(p),&m,sizeof(m))==sizeof(m)&&m.State==MEM_COMMIT&&!(m.Protect&PAGE_GUARD)&&((m.Protect&0xff)==PAGE_EXECUTE_READ||(m.Protect&0xff)==PAGE_EXECUTE_READWRITE||(m.Protect&0xff)==PAGE_EXECUTE_WRITECOPY||(m.Protect&0xff)==PAGE_EXECUTE);
}
bool is_function_start(uintptr_t p) noexcept {
    DWORD64 base=0;auto* info=RtlLookupFunctionEntry(p,&base,nullptr);
    return info&&base==image_base&&p==base+info->BeginAddress;
}
// Only match the reference's exact signatures, with a unique, unwind-validated function entry.
// https://github.com/YimMenu/YimMenuV2/blob/enhanced/src/game/pointers/Pointers.cpp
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
        // Verify the whole section is readable before scanning.
        for(auto p=text_begin;p<text_end;){MEMORY_BASIC_INFORMATION m{};if(!VirtualQuery(reinterpret_cast<void*>(p),&m,sizeof(m))||!executable(p)||(m.Protect&0xff)==PAGE_EXECUTE)return false;const auto end=reinterpret_cast<uintptr_t>(m.BaseAddress)+m.RegionSize;if(end<=p)return false;p=end;}
        return true;
    }return false;
}
// Leaf SEH guards: an exception permanently disables this provider, not a retry loop.
bool initialise_table(Program* p) noexcept { __try {init_tables(p);return true;} __except(EXCEPTION_EXECUTE_HANDLER){return false;} }
bool guarded_dispatch(NativeFn fn,ScriptCallContext* ctx) noexcept { __try {fn(ctx);return true;} __except(EXCEPTION_EXECUTE_HANDLER){return false;} }
enum class CacheResult { Ready, Unresolved, Fault };
CacheResult cache_handlers() noexcept {
    // https://github.com/YimMenu/YimMenuV2/blob/enhanced/src/game/gta/invoker/Invoker.cpp
    // The whole crossmap is translated by the game's initializer, as in the reference. Only the allowlist must
    // resolve to unique executable handlers; other entries are usable individually when they validate.
    NativeTable::seed();
    Program program{};program.count=static_cast<uint32_t>(NativeTable::size());program.entries=NativeTable::data();
    if(!initialise_table(&program))return CacheResult::Fault;
    const auto table=NativeTable::classify(executable);
    std::array<uint64_t,allowed_count> required{};
    for(size_t i=0;i<allowed_count;++i)required[i]=NativeTable::entry(*allowed_native(native_mappings[i].original));
    const auto validation=summarize_validation(required,executable);
    char message[256]{};
    std::snprintf(message,sizeof(message),
        "Enhanced: native table: total=%zu usable=%zu rejected=%zu shared=%zu",
        table.total,table.usable,table.rejected,table.shared);
    report(message);
    if(!validation.ready()){
        std::snprintf(message,sizeof(message),
            "Enhanced: handler validation: total=%zu valid_unique=%zu non_executable=%zu duplicate=%zu",
            allowed_count,validation.unique,validation.invalid,validation.duplicate);
        report(message);
        return CacheResult::Unresolved;
    }
    cached=true;return CacheResult::Ready;
}
class Port final:public NativePort {
public:
    uint64_t registered_count() const noexcept override { return cached&&!poisoned?NativeTable::usable_count():0; }
    std::optional<Cells> invoke(uint64_t h,std::initializer_list<uint64_t> a,unsigned cells) noexcept override {
        if(poisoned||!cached||a.size()>16||cells<1||cells>3)return {};
        const auto index=allowed_native(h);
        if(!index)return {};
        uint64_t result[10]{};
        const auto error=NativeInvoker::call_cells(*index,std::span<const uint64_t>(a.begin(),a.size()),result);
        if(error==native::Error::backend_fault){poisoned=true;return {};}
        if(error!=native::Error::ok)return {};
        return Cells{result[0],result[1],result[2]};
    }
};
constexpr uint32_t joaat(const char* s) noexcept {uint32_t h=0;while(*s){h+=static_cast<unsigned char>(*s++);h+=h<<10;h^=h>>6;}h+=h<<3;h^=h>>11;h+=h<<15;return h;}
// Use only a genuinely active main_persistent VM invocation. No TLS writes, no freemode context.
// https://github.com/YimMenu/YimMenuV2/blob/enhanced/src/types/rage/tlsContext.hpp
// https://github.com/YimMenu/YimMenuV2/blob/enhanced/src/types/script/scrThread.hpp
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
int vm_hook(uint64_t* stack,uint64_t** globals,void* program,void* ctx) {
    if(running&&!poisoned){
        if(!vm_seen.exchange(true))report("Enhanced: first VM callback observed; waiting for validated story context");
        if(story_context(program,ctx)&&!callback_busy.test_and_set(std::memory_order_acquire)){
            if(running&&!poisoned){
                if(!story_seen.exchange(true))report("Enhanced: first validated main_persistent context");
                const auto now=Retry::Clock::now();
                if(retry.due(now)){
                    if(!cached){
                        switch(cache_handlers()){
                        case CacheResult::Ready:
                            report("Enhanced: native handlers validated; sampling offline player");break;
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
    return original_vm(stack,globals,program,ctx);
}
} // namespace
GamePort& enhanced_game_bridge() noexcept {return bridge;}
void initialise_enhanced_game_bridge(const char* mode,void (*log)(const char*) noexcept) noexcept {
    std::lock_guard lock(install_mutex);logger=log;
    if(vm_target||running||poisoned)return;
    const auto selected=parse_mode(mode?mode:"off");
    if(selected==Mode::Off){bridge.start(false,selected,"Enhanced disabled; set explicit offline game_mode.txt to enable experimental native probe");report("Enhanced: disabled by configuration; no native calls");return;}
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
    vm_target=target;report("Enhanced: experimental native provider installed; waiting for verified main_persistent context");
}
void stop_enhanced_game_bridge() noexcept {
    running=false;bridge.stop();
    // Leave trampoline resident until process exit: no unsafe unload while a detour is in flight.
    // Stop is terminal for the process lifetime. Do not unload Aurora.dll while the game is running.
}
} // namespace aurora
