#pragma once
#include "games/gta_vi/features/player/live_wardrobe.hpp"
#include "core/native_invoker.hpp"
#include <Windows.h>
#include <cstring>
namespace aurora::vi::wardrobe {

inline constexpr native::Hash wear_hash=0x33E80177B03DA5B6ULL;
inline constexpr std::uint32_t wear_rva=0x03E82A30;
class Engine {
    using ResolveFn=std::uint64_t(*)(const void*);
    using MetaFn=std::uint64_t(*)(std::uint32_t);
    using BuildFn=std::uint8_t*(*)(std::uint8_t*,std::uint32_t,std::uint32_t,std::uint32_t);
    using ResidentFn=std::uint8_t(*)(const std::uint8_t*);
    struct Delegate { const void* ctx; std::uint64_t invoke,copy,destroy; };
    using RequestFn=void*(*)(std::uint8_t*,const std::uint8_t*,std::uint32_t,const float*,const Delegate*,const Delegate*);
    std::uintptr_t base_=0; bool ready_=false;
    static constexpr std::uintptr_t resolve_rva=0x0526E340,meta_rva=0x00FE83B0,build_rva=0x01A67930,resident_rva=0x019E4DD0,request_rva=0x007A0E80;
    static bool read(std::uintptr_t address,void* out,std::size_t n) noexcept {
        SIZE_T got=0;return address>=0x10000&&address+n>=address&&ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<const void*>(address),out,n,&got)&&got==n;
    }
    template<class T> static bool read(std::uintptr_t address,T& out) noexcept {return read(address,&out,sizeof(out));}
    template<std::size_t N> bool matches(std::uintptr_t rva,const std::uint8_t (&bytes)[N],std::size_t size) const noexcept {
        std::uint8_t actual[N]{};return rva<=size&&N<=size-rva&&read(base_+rva,actual,N)&&!std::memcmp(actual,bytes,N);
    }
    std::uint64_t resolve(Owner o) noexcept {
        alignas(16) std::uint64_t ref[2]={o.lo,o.hi};
        __try {return reinterpret_cast<ResolveFn>(base_+resolve_rva)(ref);} __except(EXCEPTION_EXECUTE_HANDLER){ready_=false;return 0;}
    }
    std::uint64_t meta(std::uint32_t ecs) noexcept {
        __try {return reinterpret_cast<MetaFn>(base_+meta_rva)(ecs);} __except(EXCEPTION_EXECUTE_HANDLER){ready_=false;return 0;}
    }
    static void bytes(Key k,std::uint8_t* out) noexcept {std::memcpy(out,&k.lo,8);std::memcpy(out+8,&k.hi,4);}
public:
    bool ready() const noexcept{return ready_;}
    void disable() noexcept{ready_=false;}
    bool initialise(std::uintptr_t base,std::size_t size) noexcept {
        base_=base;ready_=false;
        const std::uint8_t resolve_sig[]={0x56,0x48,0x83,0xEC,0x20,0xE8};
        const std::uint8_t meta_sig[]={0x89,0xC8,0x25,0,0,0x3E,0,0x3D,0,0,0x06,0};
        const std::uint8_t build_sig[]={0x56,0x57,0x55,0x53,0x48,0x83,0xEC,0x28,0x44,0x89,0xC0,0x44,0x89,0xC5,0x89,0x11,0x44,0x89,0x49,0x04,0x66,0xC7,0x41,0x09};
        const std::uint8_t resident_sig[]={0x56,0x57,0x48,0x83,0xEC,0x28,0x48,0x89,0xCE,0x48,0x8D,0x7C,0x24,0x20,0x48,0x89,0xF9,0x48,0x89,0xF2,0xE8};
        const std::uint8_t request_sig[]={0x56,0x57,0x48,0x83,0xEC,0x78,0x4C,0x89,0xC8,0x4C,0x8B,0x8C,0x24,0xB8,0,0,0,0x48,0x89,0xCF,0x48,0x8B,0x8C,0x24,0xB0,0,0,0};
        return ready_=size==0x0B06D000&&matches(resolve_rva,resolve_sig,size)&&matches(meta_rva,meta_sig,size)&&matches(build_rva,build_sig,size)&&matches(resident_rva,resident_sig,size)&&matches(request_rva,request_sig,size);
    }
    int worn(Owner o,std::uint32_t item) noexcept {
        if(!ready_)return -1;
        auto ped=resolve(o);std::uint32_t ecs=0;if(!ped||!read(ped+0x9C,ecs)||!ecs)return -1;
        auto m=meta(ecs);std::uint32_t n=0;if(!m||!read(m+0x160,n)||n>512)return -1;
        for(std::uint32_t i=0;i<n;++i){std::uint64_t block=0,def=0;std::uint32_t id=0;
            if(!read(m+0x168+8*(i/3),block)||!block||!read(block+0x28*(i%3),def)||!def||!read(def+0x50,id))return -1;
            if(id==item)return 1;
        }return 0;
    }
    int build(Owner o,std::uint32_t item,Key& out) noexcept {
        if(!ready_)return -1;
        auto ped=resolve(o);std::uint64_t info=0;std::uint32_t gender=0;
        if(!ped||!read(ped+0x20,info)||!info||!read(info+0x264,gender))return 0;
        alignas(16) std::uint8_t key[16]{};
        __try {reinterpret_cast<BuildFn>(base_+build_rva)(key,item,gender!=0&&gender!=0xF6A70676u?1u:0u,0);}
        __except(EXCEPTION_EXECUTE_HANDLER){ready_=false;return -1;}
        key[10]=0x0F;std::memcpy(&out.lo,key,8);std::memcpy(&out.hi,key+8,4);
        return static_cast<std::uint32_t>(out.lo)==item&&key[11]==0xFF?1:0;
    }
    int resident(Key k) noexcept {
        if(!ready_)return -1;alignas(16) std::uint8_t key[16]{};bytes(k,key);
        __try {return reinterpret_cast<ResidentFn>(base_+resident_rva)(key)?1:0;} __except(EXCEPTION_EXECUTE_HANDLER){ready_=false;return -1;}
    }
    int request(Key k) noexcept {
        if(!ready_)return -1;alignas(16) std::uint8_t key[16]{},out[32]{};bytes(k,key);
        alignas(16) float position[4]{};alignas(16) Delegate empty[2]{};
        __try {reinterpret_cast<RequestFn>(base_+request_rva)(out,key,0,position,&empty[0],&empty[1]);return !std::memcmp(out,key,12)?1:0;}
        __except(EXCEPTION_EXECUTE_HANDLER){ready_=false;return -1;}
    }
};
}
