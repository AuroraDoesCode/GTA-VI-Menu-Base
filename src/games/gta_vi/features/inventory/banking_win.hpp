#pragma once
#include "games/gta_vi/features/inventory/banking.hpp"
#include "core/native_context.hpp"
#include <Windows.h>
#include <cstring>
#include <cstddef>

namespace aurora::vi::banking {



class Engine {
    std::uintptr_t base_=0;
    std::size_t size_=0;
    Capabilities caps_{};
    bool hud_ready_=false;
    static constexpr std::uint32_t cash_item=0x7C407083u, bank_definition=0x545AA73Au, reason=0xBC9403C8u;
    static constexpr std::uint64_t root_rva=0x0AB56E38, resolve_rva=0x0526E340, inventory_rva=0x050AB0D0, ready_rva=0x00129270;
    static constexpr std::uint64_t cash_rva=0x00B7C9E0, bank_rva=0x00B7C910, stash_rva=0x00B7C990,total_rva=0x00B7CA30;
    static constexpr std::uint64_t wallet_pay_rva=0x011FC930,hud_rva=0x00B7CA60,currency_def_rva=0x03338D40;
    static constexpr std::uint64_t new_rva=0x02EC2410,slots_rva=0x008F8C70,change_rva=0x02EBA520,add_rva=0x015A4F20,
        free_change_rva=0x00BFE920,commit_rva=0x00DAABA0,free_rva=0x04D9C130,none_rva=0x0AB3CD80,new_id_rva=0x0ABB6900;
    static constexpr std::size_t slot_size=0x38,max_slots=64;
    struct Signature {std::uint32_t rva;std::uint8_t bytes[12];};
    static constexpr Signature read_sigs[]={
        {resolve_rva,{0x56,0x48,0x83,0xEC,0x20,0xE8,0x86,0x8F,0x1C,0xFB,0x48,0x85}},
        {inventory_rva,{0x48,0x83,0xEC,0x28,0xE8,0x17,0,0,0,0x48,0x85,0xC0}},
        {ready_rva,{0x48,0x89,0xD0,0x48,0x85,0xD2,0x74,0x0A,0x89,0xCA,0x48,0x89}},
        {cash_rva,{0x48,0x83,0xEC,0x28,0x48,0x8B,0x05,0x4D,0xA4,0xFD,0x09,0x48}},
        {bank_rva,{0x48,0x83,0xEC,0x28,0x48,0x8B,0x05,0x1D,0xA5,0xFD,0x09,0x48}},
        {stash_rva,{0x48,0x83,0xEC,0x28,0x48,0x8B,0x05,0x9D,0xA4,0xFD,0x09,0x48}},
        {total_rva,{0x48,0x83,0xEC,0x28,0x48,0x8B,0x05,0xFD,0xA3,0xFD,0x09,0x48}}
    };
    static constexpr Signature wallet_sig[]={
        {wallet_pay_rva,{0x4D,0x85,0xC9,0x0F,0x8F,0xA7,0x7E,0xCC,0x01,0x8B,0x05,0x41}}};
    static constexpr Signature hud_sig[]={
        {hud_rva,{0x48,0x83,0xEC,0x48,0x48,0x8D,0x44,0x24,0x40,0x4C,0x8D,0x5C}}};
    static constexpr Signature bank_sigs[]={
        {currency_def_rva,{0x56,0x48,0x8B,0x05,0x58,0xE8,0x87,0x07,0x48,0x85,0xC0,0x74}},
        {new_rva,{0x48,0x83,0xEC,0x28,0x89,0xD0,0x48,0x8D,0x54,0x24,0x27,0x44}},
        {slots_rva,{0x41,0x57,0x41,0x56,0x41,0x54,0x56,0x57,0x55,0x53,0x48,0x81}},
        {change_rva,{0x41,0x57,0x41,0x56,0x56,0x57,0x55,0x53,0x48,0x81,0xEC,0x48}},
        {add_rva,{0x41,0x56,0x56,0x57,0x53,0x48,0x81,0xEC,0x18,0x02,0,0}},
        {free_change_rva,{0x41,0x57,0x41,0x56,0x56,0x57,0x53,0x48,0x83,0xEC,0x20,0x48}},
        {commit_rva,{0x56,0x57,0x53,0x48,0x83,0xEC,0x20,0x48,0x89,0xD6,0x49,0x8B}},
        {free_rva,{0xE9,0x1B,0,0,0,0xCC,0xCC,0xCC,0xCC,0xCC,0xCC,0xCC}}
    };
    struct alignas(16) Slots {std::uint32_t capacity=4,count=0;std::uint8_t* data=nullptr;std::uint8_t local[4*slot_size]{};};
    static_assert(offsetof(Slots,data)==8&&offsetof(Slots,local)==16);
    struct Selected {alignas(16) std::uint8_t data[slot_size]{};std::uint32_t id=0;std::int64_t qty=0;};
    using Resolve=std::uint64_t(__fastcall*)(const native::Guid*);
    using Inventory=std::uint64_t(__fastcall*)(std::uint32_t);
    using Ready=std::uint32_t(__fastcall*)(std::uint32_t,std::uint64_t);
    using Balance=std::int64_t(__fastcall*)();
    using Pay=void(__fastcall*)(std::uint64_t,std::uint32_t*,std::uint32_t,std::int64_t,std::uint32_t,const std::uint8_t*);
    using Hud=void(__fastcall*)(std::int64_t,std::int64_t,std::int64_t,std::int64_t);
    using Definition=void*(__fastcall*)(std::uint32_t);
    using New=std::uint64_t(__fastcall*)(std::uint64_t,std::uint32_t,std::uint8_t,std::uint32_t);
    using Find=std::uint8_t(__fastcall*)(std::uint64_t,std::uint32_t,std::int64_t,Slots*,void*,void*);
    using Change=void(__fastcall*)(void*,std::uint32_t,std::int64_t,const std::uint8_t*,std::uint32_t,std::uint8_t,std::uint32_t,const std::uint8_t*,std::uint64_t,std::uint8_t);
    using Add=void(__fastcall*)(std::uint64_t,void*,std::uint8_t);
    using Free=void(__fastcall*)(void*);
    using Commit=void(__fastcall*)(std::uint64_t,std::uint32_t*,std::uint64_t*);
    using Delete=void(__fastcall*)(std::uint64_t,std::uint32_t);
    static bool read(std::uint64_t at,void* out,std::size_t n) noexcept {
        SIZE_T got=0;return at>=0x10000&&at+n>=at&&ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(at),out,n,&got)&&got==n;
    }
    template<class T> static bool read(std::uint64_t at,T& v) noexcept {return read(at,&v,sizeof(v));}
    bool executable(std::uint64_t at)const noexcept {
        MEMORY_BASIC_INFORMATION m{};
        return at>=base_&&at-base_<size_&&VirtualQuery(reinterpret_cast<void*>(at),&m,sizeof(m))&&m.State==MEM_COMMIT&&
            !(m.Protect&(PAGE_GUARD|PAGE_NOACCESS))&&(m.Protect&(PAGE_EXECUTE|PAGE_EXECUTE_READ|PAGE_EXECUTE_READWRITE|PAGE_EXECUTE_WRITECOPY));
    }
    template<std::size_t N> bool matches(const Signature(&sigs)[N])const noexcept {
        for(const auto& s:sigs){
            std::uint8_t bytes[12]{};
            if(s.rva>size_||sizeof(bytes)>size_-s.rva||!executable(base_+s.rva)||!read(base_+s.rva,bytes,sizeof(bytes))||
               std::memcmp(bytes,s.bytes,sizeof(bytes)))return false;
        }return true;
    }
    template<class T>T fn(std::uint64_t rva)const noexcept{return reinterpret_cast<T>(base_+rva);}


    bool resolve_owner(std::uint64_t lo,std::uint64_t hi,Owner& out)const noexcept {
        alignas(16) const native::Guid ped{lo,hi};
        auto entity=fn<Resolve>(resolve_rva)(&ped);
        std::uint64_t root=0;std::uint32_t active_handle=0,handle=0;
        if(!entity||!read(base_+root_rva,root)||!root||!read(root+0x9C,active_handle)||!active_handle||
           !read(entity+0x9C,handle)||handle!=active_handle)return false;
        auto inv=fn<Inventory>(inventory_rva)(handle);
        Owner o{lo,hi,inv};
        if(!inv||!read(inv+0x0C,o.id)||o.id==0xFFFFFFFFu||!read(inv+0x10,o.storage)||
           !read(inv+0x198,o.query)||!o.valid()||!fn<Ready>(ready_rva)(o.id,o.storage))return false;
        out=o;return true;
    }
    bool guarded_observe(std::uint64_t lo,std::uint64_t hi,Observation& o)const noexcept {
        __try {
            if(!resolve_owner(lo,hi,o.owner))return true;
            o.balances={fn<Balance>(cash_rva)(),fn<Balance>(bank_rva)(),fn<Balance>(stash_rva)(),fn<Balance>(total_rva)()};
            Owner after{};
            if(!resolve_owner(lo,hi,after)||after!=o.owner)o={};
            return true;
        }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
    }
    bool destroy_uncommitted(std::uint64_t tx)const noexcept {
        std::uint64_t table=0,dtor=0;
        if(!read(tx,table)||!read(table+3*8,dtor)||!executable(dtor))return false;
        reinterpret_cast<Delete>(dtor)(tx,1);return true;
    }
    Receipt bank_credit(const Owner& owner,std::int64_t amount,std::int64_t expected_balance)const noexcept {
        void* def=fn<Definition>(currency_def_rva)(bank_definition);
        std::uint32_t none=0;alignas(16) std::uint8_t id[16]{};
        if(!def||!read(base_+none_rva,none)||!read(base_+new_id_rva,id,sizeof(id)))return {Submit::NotReady};


        std::uint64_t tx=fn<New>(new_rva)(owner.query,reason,0,0);
        if(!tx)return {Submit::Refused};
        Slots slots{};slots.data=slots.local;
        const bool found=fn<Find>(slots_rva)(owner.query,cash_item,amount,&slots,def,nullptr)!=0;
        Selected chosen[max_slots]{};std::size_t used=0;std::int64_t fits=0;
        bool valid_list=slots.data&&slots.count<=slots.capacity&&slots.count<=max_slots&&
            (slots.data!=slots.local||slots.count<=4);
        if(valid_list&&found)for(std::uint32_t k=0;k<slots.count;++k){
            Selected s{};std::uint64_t a=0,b=0;
            if(!read(reinterpret_cast<std::uint64_t>(slots.data)+k*slot_size,s.data,slot_size)){valid_list=false;break;}
            std::memcpy(&a,s.data,8);std::memcpy(&b,s.data+8,8);std::memcpy(&s.id,s.data+0x30,4);std::memcpy(&s.qty,s.data+0x20,8);
            if(!a||!b||!s.id||s.qty<=0)continue;
            if(s.qty>amount-fits){valid_list=false;break;}
            chosen[used++]=s;fits+=s.qty;
        }
        Owner current{};
        const bool same_owner=valid_list&&found&&used&&fits&&resolve_owner(owner.low,owner.high,current)&&current==owner&&
            fn<Balance>(bank_rva)()==expected_balance;
        if(!same_owner){
            if(slots.data&&slots.data!=slots.local)fn<Free>(free_rva)(slots.data);
            const bool destroyed=destroy_uncommitted(tx);
            if(!valid_list||!destroyed)return {Submit::Fault};
            return !found||!used||!fits?Receipt{Submit::Full}:Receipt{Submit::NotReady};
        }
        for(std::size_t k=0;k<used;++k){
            const auto& s=chosen[k];alignas(16) std::uint8_t change[0x200]{};
            fn<Change>(change_rva)(change,cash_item,s.qty,s.data,s.id,0,reason,id,0,1);
            fn<Add>(add_rva)(tx,change,0);fn<Free>(free_change_rva)(change);
        }
        std::uint32_t changes=0;
        if(!read(tx+0x16C,changes)){
            if(slots.data&&slots.data!=slots.local)fn<Free>(free_rva)(slots.data);
            return {Submit::Fault};
        }
        if(!changes){
            const bool destroyed=destroy_uncommitted(tx);
            if(slots.data&&slots.data!=slots.local)fn<Free>(free_rva)(slots.data);
            return destroyed?Receipt{Submit::Refused}:Receipt{Submit::Fault};
        }
        std::uint32_t transaction=none;
        fn<Commit>(commit_rva)(owner.query,&transaction,&tx);
        if(slots.data&&slots.data!=slots.local)fn<Free>(free_rva)(slots.data);
        return transaction!=none?Receipt{Submit::Committed,fits}:Receipt{Submit::Refused};
    }
    Receipt guarded_credit(const Owner& owner,Account account,std::int64_t amount,std::int64_t expected_balance)const noexcept {
        __try {
            Owner current{};
            if(!resolve_owner(owner.low,owner.high,current)||current!=owner)return {Submit::NotReady};

            const auto balance=fn<Balance>(account==Account::Wallet?cash_rva:bank_rva)();
            if(balance!=expected_balance)return {Submit::NotReady};
            if(balance<0||balance>plausible_limit||balance>=limit(account))return {Submit::Full};
            if(amount>limit(account)-balance)return {Submit::NotReady};
            if(account==Account::Bank)return bank_credit(owner,amount,expected_balance);
            std::uint32_t none=0;if(!read(base_+none_rva,none))return {Submit::NotReady};
            std::uint32_t tx=none;const std::uint8_t flags=0;
            fn<Pay>(wallet_pay_rva)(owner.query,&tx,cash_item,amount,reason,&flags);
            return tx!=none?Receipt{Submit::Committed,amount}:Receipt{Submit::Refused};
        }__except(EXCEPTION_EXECUTE_HANDLER){return {Submit::Fault};}
    }
    bool guarded_hud(const Observation& o)const noexcept {
        __try {
            Owner current{};if(!resolve_owner(o.owner.low,o.owner.high,current)||current!=o.owner)return true;
            const auto& b=o.balances;fn<Hud>(hud_rva)(b.total,b.wallet,b.stash,b.bank);return true;
        }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
    }
public:
    Capabilities initialise(std::uintptr_t base,std::size_t size,std::uint32_t timestamp)noexcept{
        disable();base_=base;size_=size;
        if(!base||size!=0x0B06D000u||timestamp!=1794606036u||!matches(read_sigs))return {};
        caps_.read=true;caps_.wallet=matches(wallet_sig);caps_.bank=matches(bank_sigs);hud_ready_=matches(hud_sig);
        return caps_;
    }
    void disable()noexcept{caps_={};hud_ready_=false;}
    Capabilities capabilities()const noexcept{return caps_;}
    Observation observe(std::uint64_t lo,std::uint64_t hi)noexcept{
        Observation o{};if(!caps_.read||(!lo&&!hi))return o;
        if(!guarded_observe(lo,hi,o)){disable();return {};}
        return o.valid()?o:Observation{};
    }
    Receipt credit(const Owner& owner,Account a,std::int64_t amount,std::int64_t expected_balance)noexcept{
        if(!owner.valid()||!valid({a,Operation::Add,amount})||!(a==Account::Wallet?caps_.wallet:caps_.bank))return {Submit::NotReady};
        const auto r=guarded_credit(owner,a,amount,expected_balance);if(r.result==Submit::Fault)disable();return r;
    }
    void wallet_updated(const Observation& o)noexcept{if(hud_ready_&&o.valid()&&!guarded_hud(o))hud_ready_=false;}
};
}
