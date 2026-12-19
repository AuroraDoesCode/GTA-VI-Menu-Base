#include "games/gta_vi/features/inventory/consumables.hpp"
#include "games/gta_vi/features/weapons/live_inventory.hpp"
#include "games/gta_vi/features/inventory/item_transaction.hpp"
#include <cassert>
#include <fstream>
#include <set>
#include <string>
using namespace aurora::vi;
int main(int argc,char** argv){
    assert(argc==2);
    std::ifstream input(argv[1]);assert(input);
    std::string line;
    std::set<std::uint32_t> known,allowed;
    while(std::getline(input,line)){
        if(!line.empty()&&line.back()=='\r')line.pop_back();
        const auto h=inventory::parse_hash(line);assert(h&&known.insert(h).second);
        const auto category=line.substr(0,line.find(" | "));
        const bool expected=category=="Medical & Buffs"||category=="Drugs & Smokes"||category=="Food & Snacks"||category=="Drinks & Energy"||category=="Alcohol";
        assert(inventory::allowed(h,1)==expected);
        if(expected){allowed.insert(h);assert(inventory::allowed(h,10));}
        assert(!inventory::allowed(h,0)&&!inventory::allowed(h,11));
    }
    assert(known.size()==241&&allowed.size()==95);
    assert(inventory::allowed(0xFFB8AD1Bu,1)&&inventory::allowed(0x3C9C3511u,5));
    assert(!inventory::allowed(0,1)&&!inventory::allowed(0xffffffffu,1));
    assert(inventory::parse_hash("Cigarette | 0xffb8ad1b")==0xffb8ad1bu);
    assert(!inventory::parse_hash("bad | 0x12z45678")&&!inventory::parse_hash("bad | 0x1")&&!inventory::parse_hash("bad"));
    using namespace weapons::live_inventory;
    const auto args=make_give_item_args(1,2,3,2,4);
    assert(args[0]==1&&args[1]==2&&args[4]==3&&args[5]==give_count_one&&args[7]==2&&args[9]==4);
    assert(counted_quantity_cell(10)==0x0000000a00000001ull);
    using namespace inventory;
    using aurora::native::Guid;
    using aurora::native::Error;
    using aurora::native::Hash;
    using aurora::native::Context;
    struct Fake {int id=-1073741821, count=2; bool valid=true, available=true; Hash fail_hash=0;};
    Fake f;
    aurora::native::Invoker inv([](void* user, Hash h, Context& c) noexcept {
        auto& m=*static_cast<Fake*>(user);
        if(!m.available||m.fail_hash==h)return Error::unknown_hash;
        if(h==inventory_id_hash){assert(c.slots==2&&c.args[0]==1&&c.args[1]==2);std::memcpy(c.result,&m.id,sizeof(m.id));}
        else if(h==inventory_valid_hash){assert(c.slots==1&&uint32_t(c.args[0])==uint32_t(m.id));std::memcpy(c.result,&m.valid,sizeof(m.valid));}
        else if(h==item_count_hash){assert(c.slots==3&&uint32_t(c.args[0])==uint32_t(m.id)&&c.args[1]==0xffb8ad1bu&&c.args[2]==0);std::memcpy(c.result,&m.count,sizeof(m.count));}
        else return Error::unknown_hash;
        return Error::ok;
    },&f,4);
    Guid ped{1,2};
    const auto count=read_count(inv,ped,0xffb8ad1bu);
    assert(count&&count->id==f.id&&count->quantity==2);
    f.valid=false;assert(!read_count(inv,ped,0xffb8ad1bu));f.valid=true;
    f.count=-1;assert(read_count(inv,ped,0xffb8ad1bu)->quantity==0);
    f.count=-2;assert(!read_count(inv,ped,0xffb8ad1bu));f.count=2;
    f.available=false;assert(!read_count(inv,ped,0xffb8ad1bu));f.available=true;
    f.id=-1;assert(!read_count(inv,ped,0xffb8ad1bu));
    assert(probe_count(inv,ped,0xffb8ad1bu).stage==CountStage::NoInventory);
    f.id=count->id;
    f.fail_hash=inventory_id_hash;assert(probe_count(inv,ped,0xffb8ad1bu).stage==CountStage::IdCallFailed);
    f.fail_hash=inventory_valid_hash;assert(probe_count(inv,ped,0xffb8ad1bu).stage==CountStage::ValidityCallFailed);
    f.fail_hash=item_count_hash;assert(probe_count(inv,ped,0xffb8ad1bu).stage==CountStage::CountCallFailed);
    f.fail_hash=0;f.valid=false;assert(probe_count(inv,ped,0xffb8ad1bu).stage==CountStage::InvalidInventory);
    f.valid=true;f.count=-2;assert(probe_count(inv,ped,0xffb8ad1bu).stage==CountStage::CountOutOfRange);
    f.count=2;



    struct InventoryPort {
        uint64_t entity=100, manager_ptr=200, from_registry=300, from_ped=300, storage=400, query=500;
        uint32_t handle_value=42, internal_id=17;
        bool field_read=true, engine_ready=true;
        int expected_public=-1073741821, readiness_calls=0;
        uint64_t resolve(Guid p){assert(p.low==1&&p.high==2);return entity;}
        bool handle(uint64_t e,uint32_t& h){assert(e==entity);h=handle_value;return true;}
        uint64_t manager(){return manager_ptr;}
        uint64_t lookup(uint64_t m,int id){assert(m==manager_ptr&&id==expected_public);return from_registry;}
        uint64_t ped_inventory(uint32_t h){assert(h==handle_value);return from_ped;}
        bool fields(uint64_t inv,uint32_t& id,uint64_t& st,uint64_t& q){assert(inv==from_registry);id=internal_id;st=storage;q=query;return field_read;}
        bool ready(uint32_t id,uint64_t st){++readiness_calls;assert(id==internal_id&&st==storage);return engine_ready;}
    };
    InventoryPort p;
    const auto bound=bind_inventory(p,ped,p.expected_public);
    assert(bound&&bound.value.private_id==17&&bound.value.inventory==300&&p.readiness_calls==1);
    assert(bound.value.private_id!=uint32_t(p.expected_public));
    p.internal_id=uint32_t(p.expected_public);
    assert(bind_inventory(p,ped,p.expected_public));
    assert(bind_inventory(p,ped,-1).stage==BindStage::InvalidRequest);
    assert(bind_inventory(p,{},p.expected_public).stage==BindStage::InvalidRequest);
    p.entity=0;assert(bind_inventory(p,ped,p.expected_public).stage==BindStage::PedMissing);p.entity=100;
    p.handle_value=0;assert(bind_inventory(p,ped,p.expected_public).stage==BindStage::HandleMissing);p.handle_value=42;
    p.manager_ptr=0;assert(bind_inventory(p,ped,p.expected_public).stage==BindStage::ManagerMissing);p.manager_ptr=200;
    p.from_registry=0;assert(bind_inventory(p,ped,p.expected_public).stage==BindStage::RegistryMissing);p.from_registry=300;
    p.from_ped=0;assert(bind_inventory(p,ped,p.expected_public).stage==BindStage::PedInventoryMissing);
    p.from_ped=301;const int ready_before=p.readiness_calls;
    assert(bind_inventory(p,ped,p.expected_public).stage==BindStage::DifferentInventory&&p.readiness_calls==ready_before);p.from_ped=300;
    p.field_read=false;assert(bind_inventory(p,ped,p.expected_public).stage==BindStage::FieldsUnreadable);p.field_read=true;
    p.storage=0;assert(bind_inventory(p,ped,p.expected_public).stage==BindStage::StorageMissing);p.storage=400;
    p.query=0;assert(bind_inventory(p,ped,p.expected_public).stage==BindStage::QueryMissing);p.query=500;
    p.engine_ready=false;assert(bind_inventory(p,ped,p.expected_public).stage==BindStage::EngineNotReady);p.engine_ready=true;
    const auto same=bind_inventory(p,ped,p.expected_public);
    assert(same&&same.value==bind_inventory(p,ped,p.expected_public).value);
    p.query=501;assert(same.value!=bind_inventory(p,ped,p.expected_public).value);
    for(auto stage:{BindStage::ManagerMissing,BindStage::RegistryMissing,BindStage::PedInventoryMissing,
                    BindStage::StorageMissing,BindStage::QueryMissing,BindStage::EngineNotReady}) {
        assert(retry_preflight({SubmitResult::NotReady,stage},0));
        assert(retry_preflight({SubmitResult::NotReady,stage},preflight_window_ms-1));
        assert(!retry_preflight({SubmitResult::NotReady,stage},preflight_window_ms));
        assert(!retry_preflight({SubmitResult::Committed,stage},0));
        assert(!retry_preflight({SubmitResult::Fault,stage},0));
    }
    for(auto stage:{BindStage::DifferentInventory,BindStage::FieldsUnreadable,BindStage::OwnerChanged,BindStage::InvalidRequest,BindStage::Ready})
        assert(!retry_preflight({SubmitResult::NotReady,stage},0));
    Readback rb;
    const auto begin=[&](){rb.begin(ped,0xffb8ad1bu,3,*count,100);};
    const auto after=[&](int n){return Count{count->id,n};};
    begin();assert(rb.poll(ped,after(2),200,true)==Result::Waiting);
    assert(rb.poll(ped,after(5),300,true)==Result::Verified&&!rb.active);
    begin();assert(rb.poll(ped,after(3),200,true)==Result::Waiting);
    assert(rb.poll(ped,after(3),5100,true)==Result::Partial);
    begin();assert(rb.poll(ped,after(2),5100,true)==Result::Unchanged);
    begin();assert(rb.poll(ped,{},5100,true)==Result::Unavailable);
    begin();assert(rb.poll({1,3},after(5),200,true)==Result::OwnerChanged);
    begin();assert(rb.poll(ped,Count{2,5},200,true)==Result::OwnerChanged);
    begin();assert(rb.poll(ped,after(6),200,true)==Result::Unexpected);
    begin();assert(rb.poll(ped,after(5),200,false)==Result::OwnerChanged);
}
