#include "games/gta_vi/natives/ped_spawn.hpp"
#include <cassert>
using namespace aurora;
using namespace aurora::native;
namespace ps=aurora::native::ped_spawn;
constexpr std::uint64_t key=0xF0123456789ABCDEULL;
constexpr Guid npc{12,34};
struct Mock{bool exists=true,ped=true,visible=true;std::uint64_t model=key;int writes=0;};
Error dispatch(void* p,Hash h,Context& c) noexcept {
    auto& m=*static_cast<Mock*>(p);
    auto ret=[&](auto v){std::memcpy(c.result,&v,sizeof(v));};
    if(h==ps::required[1].hash){assert(c.slots==14&&c.args[0]==key&&c.args[13]==99);ret(std::uint64_t{1234});return Error::ok;}
    assert(c.args[0]==npc.low&&c.args[1]==npc.high);
    if(h==vh(VExists))ret(m.exists);
    else if(h==ps::required[2].hash)ret(m.ped);
    else if(h==anchors[7].hash)ret(m.model);
    else if(h==player_anchors[3].hash){assert(c.slots==3&&c.args[2]==1);++m.writes;}
    else if(h==player_anchors[4].hash)ret(m.visible);
    else return Error::unknown_hash;
    return Error::ok;
}
int main(){
    auto cells=ps::cells(key,{1,2,3,0},90,99);
    assert(cells[0]==key&&cells[4]==1&&cells[5]==0&&cells[6]==1&&cells[9]==static_cast<std::uint32_t>(-15793149)&&cells[10]==1&&cells[13]==99);
    float p[4]{};std::memcpy(p,cells.data()+1,12);std::memcpy(p+3,cells.data()+3,4);assert(p[0]==1&&p[1]==2&&p[2]==3&&p[3]==90);
    VehicleAction a{VehicleKind::SpawnPed};assert(!valid_vehicle_action(a));a.model=key;assert(valid_vehicle_action(a));a.spawn_count=2;assert(!valid_vehicle_action(a));a.spawn_count=1;a.on=true;assert(!valid_vehicle_action(a));
    Vec3 out{};assert(ps::nearby({1,2,3,0},{1,0,0,0},out)&&out.x==5&&out.y==2&&out.z==3.25f);assert(!ps::nearby({}, {},out));
    Mock m;Invoker inv(dispatch,&m,4);auto result=ps::create(inv,key,{1,2,3,0},90,99);assert(result&&result.value==1234);assert(!ps::create(inv,key,{},0,0));
    assert(ps::verify(inv,npc,key));m.ped=false;assert(!ps::verify(inv,npc,key));m.ped=true;m.model=1;assert(!ps::verify(inv,npc,key));m.model=key;m.exists=false;assert(!ps::verify(inv,npc,key));
    assert(ps::show(inv,npc)&&m.writes==1);m.visible=false;assert(!ps::show(inv,npc)&&m.writes==2);
    ps::Registry reg;assert(reg.add(npc,key));assert(!reg.add(npc,key));assert(!reg.add({},key));for(unsigned i=1;i<32;++i)assert(reg.add({100+i,1},key));assert(reg.count==32&&!reg.add({999,1},key));
    assert(reg.prune([](const ps::Record& r){return r.entity.low==12?0:r.entity.low==101?-1:1;})==1);
    assert(reg.count==31&&reg.records[0].entity.low==101&&reg.add({999,1},key));
}
