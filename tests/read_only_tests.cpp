#include "games/gta_vi/natives/read_only.hpp"
#include <cstdlib>
#include <iostream>
using namespace aurora::native;
struct Mock {int calls=0;bool bad=false;};
void check(bool value){if(!value)std::abort();}
Error run(void* u,Hash h,Context& c) noexcept {
    auto& m=*static_cast<Mock*>(u);++m.calls;
    if(c.slots<2||c.args[0]!=123||c.args[1]!=456||c.tail!=4)return Error::backend_fault;
    if(h==anchors[4].hash){if(c.slots!=3||c.args[2]!=1)return Error::backend_fault;Vec3 v{m.bad?INFINITY:1.5f,2.5f,3.5f,0};std::memcpy(c.result,&v,sizeof(v));}
    else if(h==anchors[5].hash){if(c.slots!=2)return Error::backend_fault;int hp=100;std::memcpy(c.result,&hp,4);}
    else if(h==anchors[6].hash){if(c.slots!=2)return Error::backend_fault;float heading=90;std::memcpy(c.result,&heading,4);}
    else if(h==anchors[7].hash){if(c.slots!=2)return Error::backend_fault;std::uint64_t model=0x6B13B6B43F959856ULL;std::memcpy(c.result,&model,8);}
    else if(h==anchors[8].hash){if(c.slots!=5||c.args[2]||c.args[3]||c.args[4])return Error::backend_fault;unsigned v=1;std::memcpy(c.result,&v,4);}
    else return Error::unknown_hash;
    return Error::ok;
}
int main(){Mock m;Invoker i(run,&m,4);PlayerReadout p{};check(!read_player(i,{},p)&&m.calls==0);check(read_player(i,{123,456},p)&&m.calls==5&&p.health==100&&p.coords.y==2.5f&&p.heading==90&&p.model==0x6B13B6B43F959856ULL&&p.in_vehicle);m.bad=true;check(!read_player(i,{123,456},p)&&m.calls==6);std::cout<<"Read-only snapshot tests passed\n";}
