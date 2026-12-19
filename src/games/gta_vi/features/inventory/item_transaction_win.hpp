#pragma once
#include "games/gta_vi/features/inventory/item_transaction.hpp"
#include <Windows.h>
#include <cstring>
namespace aurora::vi::inventory {



class TransactionEngine {
    std::uintptr_t base_=0;
    std::size_t size_=0;
    bool ready_=false;
    static constexpr uint64_t resolve_rva=0x0526E340, inventory_rva=0x050AB0D0, ready_rva=0x00129270;


    static constexpr uint64_t manager_rva=0x0A922BD8,lookup_rva=0x00B44D50;
    static constexpr uint64_t new_rva=0x02EC2410, slots_rva=0x008F8C70, change_rva=0x02EBA520, add_rva=0x015A4F20,
        free_change_rva=0x00BFE920, commit_rva=0x00DAABA0, free_rva=0x04D9C130;
    static constexpr uint64_t none_rva=0x0AB3CD80, new_id_rva=0x0ABB6900;
    static constexpr uint32_t reason=0xBC9403C8;
    static constexpr size_t slot_size=0x38;
    struct Signature {uint32_t rva;uint8_t bytes[12];};
    static constexpr Signature signatures[]={
        {resolve_rva,{0x56,0x48,0x83,0xEC,0x20,0xE8,0x86,0x8F,0x1C,0xFB,0x48,0x85}},
        {inventory_rva,{0x48,0x83,0xEC,0x28,0xE8,0x17,0,0,0,0x48,0x85,0xC0}},
        {lookup_rva,{0x56,0x57,0x53,0x48,0x83,0xEC,0x20,0x48,0x8D,0xB1,0x00,0x78}},
        {ready_rva,{0x48,0x89,0xD0,0x48,0x85,0xD2,0x74,0x0A,0x89,0xCA,0x48,0x89}},
        {new_rva,{0x48,0x83,0xEC,0x28,0x89,0xD0,0x48,0x8D,0x54,0x24,0x27,0x44}},
        {slots_rva,{0x41,0x57,0x41,0x56,0x41,0x54,0x56,0x57,0x55,0x53,0x48,0x81}},
        {change_rva,{0x41,0x57,0x41,0x56,0x56,0x57,0x55,0x53,0x48,0x81,0xEC,0x48}},
        {add_rva,{0x41,0x56,0x56,0x57,0x53,0x48,0x81,0xEC,0x18,0x02,0,0}},
        {free_change_rva,{0x41,0x57,0x41,0x56,0x56,0x57,0x53,0x48,0x83,0xEC,0x20,0x48}},
        {commit_rva,{0x56,0x57,0x53,0x48,0x83,0xEC,0x20,0x48,0x89,0xD6,0x49,0x8B}},
        {free_rva,{0xE9,0x1B,0,0,0,0xCC,0xCC,0xCC,0xCC,0xCC,0xCC,0xCC}}
    };
    struct alignas(16) Slots {uint32_t capacity=4,count=0;uint8_t* data=nullptr;uint8_t local[4*slot_size]{};};
    static_assert(offsetof(Slots,data)==8&&offsetof(Slots,local)==16);
    using Resolve=uint64_t(__fastcall*)(const native::Guid*);
    using Inventory=uint64_t(__fastcall*)(uint32_t);
    using Lookup=uint64_t(__fastcall*)(uint64_t,int);
    using Ready=uint32_t(__fastcall*)(uint32_t,uint64_t);
    using New=uint64_t(__fastcall*)(uint64_t,uint32_t,uint8_t,uint32_t);
    using Find=uint8_t(__fastcall*)(uint64_t,uint32_t,int64_t,Slots*,void*,void*);
    using Change=void(__fastcall*)(void*,uint32_t,int64_t,const uint8_t*,uint32_t,uint8_t,uint32_t,const uint8_t*,uint64_t,uint8_t);
    using Add=void(__fastcall*)(uint64_t,void*,uint8_t);
    using Free=void(__fastcall*)(void*);
    using Commit=void(__fastcall*)(uint64_t,uint32_t*,uint64_t*);
    using Delete=void(__fastcall*)(uint64_t,uint32_t);
    static bool read(uint64_t at,void* out,size_t n) noexcept {
        SIZE_T got=0;return at>=0x10000&&at+n>=at&&ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(at),out,n,&got)&&got==n;
    }
    template<class T> static bool read(uint64_t at,T& v) noexcept{return read(at,&v,sizeof(v));}
    bool executable(uint64_t at) const noexcept {
        MEMORY_BASIC_INFORMATION m{};
        return at>=base_&&at-base_<size_&&VirtualQuery(reinterpret_cast<void*>(at),&m,sizeof(m))&&m.State==MEM_COMMIT&&
            !(m.Protect&(PAGE_GUARD|PAGE_NOACCESS))&&(m.Protect&(PAGE_EXECUTE|PAGE_EXECUTE_READ|PAGE_EXECUTE_READWRITE|PAGE_EXECUTE_WRITECOPY));
    }
    template<class T> T fn(uint64_t rva)const noexcept{return reinterpret_cast<T>(base_+rva);}
    bool destroy_uncommitted(uint64_t tx) noexcept {
        uint64_t table=0,destructor=0;
        if(!read(tx,table)||!read(table+3*8,destructor)||!executable(destructor))return false;
        reinterpret_cast<Delete>(destructor)(tx,1);return true;
    }
    struct BindingPort {
        TransactionEngine& e;
        uint64_t resolve(native::Guid ped)const noexcept {
            alignas(16) const native::Guid ref=ped;
            return e.fn<Resolve>(resolve_rva)(&ref);
        }
        bool handle(uint64_t entity,uint32_t& value)const noexcept {return read(entity+0x9C,value);}
        uint64_t manager()const noexcept {uint64_t value=0;return read(e.base_+manager_rva,value)?value:0;}
        uint64_t lookup(uint64_t manager,int id)const noexcept {return e.fn<Lookup>(lookup_rva)(manager,id);}
        uint64_t ped_inventory(uint32_t handle)const noexcept {return e.fn<Inventory>(inventory_rva)(handle);}
        bool fields(uint64_t inv,uint32_t& id,uint64_t& storage,uint64_t& query)const noexcept {
            return read(inv+0x0C,id)&&read(inv+0x10,storage)&&read(inv+0x198,query);
        }
        bool ready(uint32_t id,uint64_t storage)const noexcept {return e.fn<Ready>(ready_rva)(id,storage)!=0;}
    };


    SubmitReceipt guarded_submit(native::Guid ped,int expected_id,uint32_t item,unsigned qty) noexcept {
        __try {
            BindingPort port{*this};
            const auto binding=bind_inventory(port,ped,expected_id);
            if(!binding)return {SubmitResult::NotReady,binding.stage,binding.value.private_id};
            const auto query=binding.value.query;
            uint32_t none=0;alignas(16) uint8_t instance[16]{};
            if(!read(base_+none_rva,none)||!read(base_+new_id_rva,instance,sizeof(instance)))return {SubmitResult::Unavailable};
            uint64_t tx=fn<New>(new_rva)(query,reason,0,0);
            if(!tx)return {SubmitResult::Rejected};
            for(unsigned j=0;j<qty;++j){
                Slots slots{};slots.data=slots.local;
                const bool found=fn<Find>(slots_rva)(query,item,1,&slots,nullptr,nullptr)!=0;
                alignas(16) uint8_t slot[slot_size]{};
                uint32_t slot_id=0;
                if(!slots.data||slots.count>slots.capacity||slots.count>256||(slots.data==slots.local&&slots.count>4))
                    return {SubmitResult::Fault};
                {
                    for(uint32_t k=0;found&&k<slots.count;++k){
                        uint8_t candidate[slot_size]{};
                        if(!read(reinterpret_cast<uint64_t>(slots.data)+k*slot_size,candidate,sizeof(candidate)))return {SubmitResult::Fault};
                        uint64_t lo=0,hi=0;uint32_t sid=0;
                        std::memcpy(&lo,candidate,8);std::memcpy(&hi,candidate+8,8);std::memcpy(&sid,candidate+0x30,4);
                        if(lo&&hi&&sid){std::memcpy(slot,candidate,slot_size);slot_id=sid;break;}
                    }
                }
                if(slots.data&&slots.data!=slots.local)fn<Free>(free_rva)(slots.data);
                if(!slot_id)break;
                alignas(16) uint8_t change[0x200]{};
                fn<Change>(change_rva)(change,item,1,slot,slot_id,0,reason,instance,0,1);
                fn<Add>(add_rva)(tx,change,0);
                fn<Free>(free_change_rva)(change);
            }
            uint32_t changes=0;
            if(!read(tx+0x16C,changes))return {SubmitResult::Fault};
            if(!changes)return {destroy_uncommitted(tx)?SubmitResult::NoSlot:SubmitResult::Fault,BindStage::Ready,binding.value.private_id};

            const auto current=bind_inventory(port,ped,expected_id);
            if(!current||current.value!=binding.value)
                return {destroy_uncommitted(tx)?SubmitResult::NotReady:SubmitResult::Fault,BindStage::OwnerChanged,binding.value.private_id};
            uint32_t transaction=none;
            fn<Commit>(commit_rva)(query,&transaction,&tx);
            return {transaction==none?SubmitResult::Rejected:SubmitResult::Committed,BindStage::Ready,binding.value.private_id};
        } __except(EXCEPTION_EXECUTE_HANDLER){return {SubmitResult::Fault};}
    }
public:
    bool initialise(uint64_t base,size_t size,uint32_t timestamp) noexcept {
        ready_=false;base_=base;size_=size;
        if(!base||size!=0x0B06D000u||timestamp!=1794606036u||manager_rva>size||sizeof(uint64_t)>size-manager_rva)return false;
        for(const auto& s:signatures){
            uint8_t bytes[12]{};
            if(s.rva>size||sizeof(bytes)>size-s.rva||!executable(base+s.rva)||!read(base+s.rva,bytes,sizeof(bytes))||
               std::memcmp(bytes,s.bytes,sizeof(bytes)))return false;
        }
        return ready_=true;
    }
    SubmitReceipt submit(native::Guid ped,int inventory_id,uint32_t hash,unsigned qty) noexcept {
        if(!ready_)return {SubmitResult::Unavailable};
        if(!(ped.low||ped.high)||inventory_id==-1||!allowed(hash,qty))return {SubmitResult::NotReady,BindStage::InvalidRequest};
        const auto result=guarded_submit(ped,inventory_id,hash,qty);
        if(result.result==SubmitResult::Fault)ready_=false;
        return result;
    }
};
}
