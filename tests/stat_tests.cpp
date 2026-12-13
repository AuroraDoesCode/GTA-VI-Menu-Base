#include "games/gta_vi/natives/stat_actions.hpp"
#include <cassert>
#include <limits>
#include <iostream>
using namespace aurora;using namespace aurora::native;
struct Fake{StatId id{0x1234,0x5678,0x9abc};StatValue value{17,1.5f,true};bool valid=true;int writes=0;};
static Error mock(void* u,Hash h,Context& c) noexcept {
    auto& f=*static_cast<Fake*>(u);auto* id=reinterpret_cast<StatArg*>(c.args[0]);assert(id->id==f.id);assert(reinterpret_cast<std::uintptr_t>(id)%16==0);
    bool result=f.valid;
    if(h==stat_anchors[0].hash){assert(c.slots==1);}
    else for(int i=0;i<3;i++){
        if(h==stat_anchors[1+i].hash){assert(c.slots==2);auto* out=reinterpret_cast<void*>(c.args[1]);if(i==0)std::memcpy(out,&f.value.integer,4);else if(i==1)std::memcpy(out,&f.value.decimal,4);else *static_cast<std::uint64_t*>(out)=f.value.boolean;}
        if(h==stat_anchors[4+i].hash){assert(c.slots==3&&c.args[2]==1);++f.writes;if(i==0)std::memcpy(&f.value.integer,&c.args[1],4);else if(i==1)std::memcpy(&f.value.decimal,&c.args[1],4);else f.value.boolean=c.args[1]!=0;}
    }
    *static_cast<std::uint64_t*>(c.result)=result?1:0;return Error::ok;
}
int main(){Fake f;Invoker inv(mock,&f,4);StatValue v{};assert(read_stat(inv,f.id,StatType::Integer,v)&&v.integer==17);assert(write_stat(inv,f.id,StatType::Integer,v,{23,0,false},v)&&v.integer==23);assert(f.writes==1);StatValue stale{17,0,false};assert(!write_stat(inv,f.id,StatType::Integer,stale,{99,0,false},v)&&f.writes==1);assert(read_stat(inv,f.id,StatType::Float,v)&&v.decimal==1.5f);assert(write_stat(inv,f.id,StatType::Float,v,{0,2.5f,false},v)&&v.decimal==2.5f);assert(!write_stat(inv,f.id,StatType::Float,v,{0,std::numeric_limits<float>::quiet_NaN(),false},v));assert(read_stat(inv,f.id,StatType::Boolean,v)&&v.boolean);assert(write_stat(inv,f.id,StatType::Boolean,v,{},v)&&!v.boolean);f.valid=false;assert(!read_stat(inv,f.id,StatType::Boolean,v));assert(f.writes==3);std::uint32_t hash=0;assert(stat_hash("0xDEADBEEF",hash)&&hash==0xdeadbeef);assert(!stat_hash("12zz",hash)&&!stat_hash("100000000",hash));StatsSnapshot s;s.matches[0]=f.id;s.count=1;assert(stat_member(s,f.id)&&!stat_member(s,{1,2,3}));std::cout<<"Stats tests passed\n";}
