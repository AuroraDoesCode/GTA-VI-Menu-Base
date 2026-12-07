#include "natives/player_actions.hpp"
#include <iostream>
#include <cstdlib>
using namespace aurora;using namespace aurora::native;
void check(bool v){if(!v)std::abort();}
struct Mock{Hash h{};std::array<uint64_t,8> a{};std::array<uint64_t,4> sets{};unsigned calls{},slots{},grants{};bool fail=false;};
Error backend(void* data,Hash h,Context& c) noexcept{auto& m=*static_cast<Mock*>(data);m.h=h;++m.calls;m.slots=c.slots;for(int i=0;i<c.slots;++i)m.a[i]=c.args[i];if(h==extra_player_anchors[4].hash&&m.grants<4)m.sets[m.grants++]=c.args[2];return m.fail?Error::backend_fault:Error::ok;}
int main(){Mock m;Invoker inv(backend,&m,4);Guid g{123,456};GameSnapshot s{};s.player_valid=s.extras_valid=true;s.health=170;s.max_health=170;
check(!execute_action(inv,g,{ActionKind::InfiniteAmmo,true},s)&&m.calls==0);s.player_extra_mask=31;
check(execute_action(inv,g,{ActionKind::InfiniteAmmo,true},s)&&m.h==extra_player_anchors[2].hash&&m.slots==3&&m.a[0]==123&&m.a[1]==456&&m.a[2]==1);
check(execute_action(inv,g,{ActionKind::InfiniteAmmo,false},s)&&m.a[2]==0);
check(execute_action(inv,g,{ActionKind::RefillAmmo},s)&&m.slots==2);
check(execute_action(inv,g,{ActionKind::Seatbelt,true},s)&&m.a[2]==1);
check(execute_action(inv,g,{ActionKind::Heading,false,180},s)&&m.slots==3);s.in_vehicle=true;
auto n=m.calls;check(!execute_action(inv,g,{ActionKind::Heading,false,180},s)&&m.calls==n);s.in_vehicle=false;
check(!execute_action(inv,g,{ActionKind::Heading,false,NAN},s));check(!execute_action(inv,g,{ActionKind::GiveWeaponSet,false,4},s));check(!execute_action(inv,g,{ActionKind::GiveWeaponSet,false,.5f},s));check(m.calls==n);
check(execute_action(inv,g,{ActionKind::GiveWeaponSet,false,2},s)&&m.a[2]==weapon_sets[2]&&m.a[3]==joaat("loadout")&&m.slots==4);
m.grants=0;check(execute_action(inv,g,{ActionKind::GiveAllWeapons},s)&&m.grants==4);for(unsigned i=0;i<4;++i)check(m.sets[i]==weapon_sets[i]);
check(joaat("LOADOUT_CHEAT_BASIC_WEAPONS")==weapon_sets[0]);check(joaat("LOADOUT_CHEAT_GUNSLINGER_WEAPONS")==weapon_sets[1]);check(joaat("LOADOUT_CHEAT_HEAVY_WEAPONS")==weapon_sets[2]);check(joaat("LOADOUT_CHEAT_STEALTH_WEAPONS")==weapon_sets[3]);
n=m.calls;m.fail=true;check(!execute_action(inv,g,{ActionKind::GiveAllWeapons},s)&&m.calls==n+1);std::cout<<"Extra player native ABI, validation, weapon collection checks passed\n";}
