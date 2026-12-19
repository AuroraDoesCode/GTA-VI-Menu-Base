#pragma once
#include "games/gta_vi/features/inventory/consumables.hpp"
#include "core/native_invoker.hpp"
#include <optional>
#include <cstdint>
namespace aurora::vi::inventory {


inline constexpr native::Hash inventory_id_hash=0x5C09919CEC2DCB5DULL;
inline constexpr native::Hash inventory_valid_hash=0x966C9177B27F5C85ULL;
inline constexpr native::Hash item_count_hash=0x0368842118780FA2ULL;
inline constexpr std::array count_hashes{inventory_id_hash,inventory_valid_hash,item_count_hash};
struct Count {int id=-1, quantity=-1;};
enum class CountStage {Ready, InvalidRequest, IdCallFailed, NoInventory, ValidityCallFailed, InvalidInventory, CountCallFailed, CountOutOfRange};
struct CountReport {
    CountStage stage=CountStage::InvalidRequest;
    Count value{};
    native::Error error=native::Error::ok;
    explicit operator bool()const noexcept{return stage==CountStage::Ready;}
};
inline CountReport probe_count(native::Invoker& inv,native::Guid ped,uint32_t hash) noexcept {
    if(!(ped.low||ped.high)||!hash)return {};
    auto id=inv.invoke<int>(inventory_id_hash,ped);
    if(!id)return {CountStage::IdCallFailed,{},id.error};

    if(id.value==-1)return {CountStage::NoInventory};
    auto valid=inv.invoke<bool>(inventory_valid_hash,id.value);
    if(!valid)return {CountStage::ValidityCallFailed,{id.value,-1},valid.error};
    if(!valid.value)return {CountStage::InvalidInventory,{id.value,-1}};
    auto count=inv.invoke<int>(item_count_hash,id.value,hash,false);

    if(!count)return {CountStage::CountCallFailed,{id.value,-1},count.error};
    if(count.value<-1||count.value>999999)return {CountStage::CountOutOfRange,{id.value,-1}};
    return {CountStage::Ready,{id.value,count.value==-1?0:count.value}};
}
inline std::optional<Count> read_count(native::Invoker& inv,native::Guid ped,uint32_t hash) noexcept {
    const auto r=probe_count(inv,ped,hash);
    return r?std::optional<Count>{r.value}:std::nullopt;
}
inline constexpr const char* count_message(CountStage stage) noexcept {
    switch(stage){
    case CountStage::IdCallFailed:return "Player inventory: ID getter failed";
    case CountStage::NoInventory:return "Player has no inventory; restore the original character";
    case CountStage::ValidityCallFailed:return "Player inventory: validity getter failed";
    case CountStage::InvalidInventory:return "Player inventory: native reports invalid inventory";
    case CountStage::CountCallFailed:return "Player inventory: item count getter failed";
    case CountStage::CountOutOfRange:return "Player inventory: item count out of range";
    case CountStage::Ready:return "Player inventory count read";
    default:return "Invalid player inventory request";
    }
}
enum class SubmitResult {Committed,Unavailable,NotReady,NoSlot,Rejected,Fault};



enum class BindStage {NotChecked, Ready, InvalidRequest, PedMissing, HandleMissing,
    ManagerMissing, RegistryMissing, PedInventoryMissing, DifferentInventory,
    FieldsUnreadable, StorageMissing, QueryMissing, EngineNotReady, OwnerChanged};
struct Binding {
    std::uint64_t entity=0, inventory=0, storage=0, query=0;
    std::uint32_t handle=0, private_id=0xffffffffu;
    bool operator==(const Binding&)const=default;
};
struct BindReport {
    BindStage stage=BindStage::NotChecked;
    Binding value{};
    explicit operator bool()const noexcept{return stage==BindStage::Ready;}
};


template<class Port>
BindReport bind_inventory(Port& p,native::Guid ped,int public_id) noexcept {
    BindReport r{};
    auto& b=r.value;
    auto fail=[&](BindStage stage){r.stage=stage;return r;};
    if(!(ped.low||ped.high)||public_id==-1)return fail(BindStage::InvalidRequest);
    b.entity=p.resolve(ped);
    if(!b.entity)return fail(BindStage::PedMissing);
    if(!p.handle(b.entity,b.handle)||!b.handle)return fail(BindStage::HandleMissing);
    const auto manager=p.manager();
    if(!manager)return fail(BindStage::ManagerMissing);
    b.inventory=p.lookup(manager,public_id);
    if(!b.inventory)return fail(BindStage::RegistryMissing);
    const auto by_ped=p.ped_inventory(b.handle);
    if(!by_ped)return fail(BindStage::PedInventoryMissing);
    if(by_ped!=b.inventory)return fail(BindStage::DifferentInventory);
    if(!p.fields(b.inventory,b.private_id,b.storage,b.query))return fail(BindStage::FieldsUnreadable);
    if(!b.storage)return fail(BindStage::StorageMissing);
    if(!b.query)return fail(BindStage::QueryMissing);
    if(!p.ready(b.private_id,b.storage))return fail(BindStage::EngineNotReady);
    r.stage=BindStage::Ready;
    return r;
}
struct SubmitReceipt {
    SubmitResult result=SubmitResult::NotReady;
    BindStage stage=BindStage::NotChecked;
    std::uint32_t private_id=0xffffffffu;
};
inline constexpr const char* bind_message(BindStage stage) noexcept {
    switch(stage) {
    case BindStage::Ready:return "Inventory resolved";
    case BindStage::InvalidRequest:return "Invalid player inventory request";
    case BindStage::PedMissing:return "Player inventory: character resolver returned no entity";
    case BindStage::HandleMissing:return "Player inventory: character handle unavailable";
    case BindStage::ManagerMissing:return "Player inventory: manager unavailable";
    case BindStage::RegistryMissing:return "Player inventory: native ID not found in registry";
    case BindStage::PedInventoryMissing:return "Player inventory: character has no resolved inventory";
    case BindStage::DifferentInventory:return "Player inventory: registry and character inventories differ";
    case BindStage::FieldsUnreadable:return "Player inventory: transaction fields unreadable";
    case BindStage::StorageMissing:return "Player inventory: storage not ready";
    case BindStage::QueryMissing:return "Player inventory: transaction query not ready";
    case BindStage::EngineNotReady:return "Player inventory: game reports not ready";
    case BindStage::OwnerChanged:return "Item grant cancelled: inventory changed before commit";
    default:return "Player inventory: not checked";
    }
}
inline constexpr std::uint64_t preflight_window_ms=2000;


inline constexpr bool retry_preflight(SubmitReceipt r,std::uint64_t elapsed) noexcept {
    if(r.result!=SubmitResult::NotReady||elapsed>=preflight_window_ms)return false;
    switch(r.stage){
    case BindStage::ManagerMissing:case BindStage::RegistryMissing:case BindStage::PedInventoryMissing:
    case BindStage::StorageMissing:case BindStage::QueryMissing:case BindStage::EngineNotReady:return true;
    default:return false;
    }
}
enum class Result {Waiting,Verified,Partial,Unchanged,Unavailable,OwnerChanged,Unexpected};
inline constexpr const char* message(SubmitResult result) noexcept {
    switch(result){
    case SubmitResult::Committed:return "Item transaction submitted; verifying count";
    case SubmitResult::Unavailable:return "Item transaction unavailable on this build";
    case SubmitResult::NotReady:return "Character inventory is not ready";
    case SubmitResult::NoSlot:return "No compatible inventory slot; item not granted";
    case SubmitResult::Rejected:return "Game refused item transaction";
    case SubmitResult::Fault:return "Inventory transaction fault; further item grants disabled";
    }
    return "Item transaction unavailable";
}
inline constexpr const char* message(SubmitReceipt r) noexcept {
    return r.result==SubmitResult::NotReady&&r.stage!=BindStage::NotChecked?bind_message(r.stage):message(r.result);
}
inline constexpr const char* message(Result result) noexcept {
    switch(result){
    case Result::Waiting:return "Item transaction submitted; verifying count";
    case Result::Verified:return "Success: requested item quantity verified";
    case Result::Partial:return "Partial item grant: count increased by less than requested";
    case Result::Unchanged:return "Item count unchanged after transaction";
    case Result::Unavailable:return "Item transaction submitted; count readback unavailable";
    case Result::OwnerChanged:return "Item verification stopped: player or inventory changed";
    case Result::Unexpected:return "Inventory count changed by an unexpected amount";
    }
    return "Item verification unavailable";
}
struct Readback {
    native::Guid owner{};
    uint32_t hash=0;
    unsigned requested=0;
    Count before{};
    int after=-1;
    uint64_t deadline=0;
    bool active=false;
    void begin(native::Guid ped,uint32_t item,unsigned qty,Count count,uint64_t now) noexcept {
        owner=ped;hash=item;requested=qty;before=count;after=-1;deadline=now+5000;active=true;
    }
    Result poll(native::Guid ped,std::optional<Count> count,uint64_t now,bool usable) noexcept {
        if(!active)return Result::Unavailable;
        auto finish=[&](Result r){active=false;return r;};
        if(!usable||ped.low!=owner.low||ped.high!=owner.high)return finish(Result::OwnerChanged);
        if(count&&count->id!=before.id)return finish(Result::OwnerChanged);
        if(count){
            after=count->quantity;
            const auto delta=after-before.quantity;
            if(delta==int(requested))return finish(Result::Verified);
            if(delta>int(requested)||delta<0)return finish(Result::Unexpected);
            if(now>=deadline)return finish(delta>0?Result::Partial:Result::Unchanged);
        }else if(now>=deadline)return finish(Result::Unavailable);
        return Result::Waiting;
    }
};
}
