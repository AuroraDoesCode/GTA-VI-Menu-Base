#include "games/gta_v_legacy/backend.hpp"
#include "games/gta_v_enhanced/backend.hpp"
#include "games/gta_v_legacy/crossmap.hpp"
#include "games/gta_v_enhanced/crossmap.hpp"
#include <cstdlib>
#include <iostream>
using namespace aurora;
namespace h=v_player::h;
void check(bool v,const char* msg){if(!v){std::cerr<<msg<<'\n';std::exit(1);}}
template<class Base> struct Mock:Base {
 int armour=20,wanted=2,rag=1,draw=1,tex=0,ped_camera=0,vehicle_camera=1,ammo=25;uint32_t weapon=123; uint32_t catalog_weapon=v_player::scenario_hash("WEAPON_PISTOL");bool owned=false,attachment=false;int stock=0,tint=0;float launch=0;float stamina=30,run=1,swim=1;bool in_scenario=false;int writes=0;bool supported=true,deny=false;
 bool player_native_available(uint64_t)const noexcept override{return supported;}
 std::optional<std::array<uint64_t,3>> invoke(uint64_t hash,std::initializer_list<uint64_t> args,unsigned=1) noexcept override{
  auto a=args.begin();auto out=[](int v){return std::array<uint64_t,3>{uint32_t(v),0,0};};
  if(hash==h::armour)return out(armour);if(hash==h::max_armour)return out(100);if(hash==h::stamina)return out(std::bit_cast<int32_t>(stamina));if(hash==h::ragdoll)return out(rag);if(hash==h::wanted_cap)return out(5);if(hash==h::wanted)return out(wanted);
  if(hash==h::drawable)return out(draw);if(hash==h::texture)return out(tex);if(hash==h::draw_count)return out(3);if(hash==h::texture_count)return out(2);if(hash==h::palette)return out(0);if(hash==h::valid_component)return out(1);if(hash==h::using_scenario)return out(in_scenario);if(hash==h::ped_camera)return out(ped_camera);if(hash==h::vehicle_camera)return out(vehicle_camera);if(hash==h::weapon)return out(weapon);if(hash==h::valid_weapon)return out(a[0]==weapon||a[0]==catalog_weapon);if(hash==h::ammo)return out(a[1]==catalog_weapon?stock:ammo);
  if(hash==h::weapon_owned)return out(a[1]==catalog_weapon&&owned);if(hash==h::weapon_max_ammo){check(args.size()==3&&a[1]==catalog_weapon,"maximum ammo ABI");*reinterpret_cast<int*>(a[2])=120;return out(1);}
  if(hash==h::component_compatible)return out(a[0]==catalog_weapon&&a[1]==456);if(hash==h::component_owned)return out(attachment);if(hash==h::weapon_tint_count)return out(8);if(hash==h::weapon_tint)return out(tint);
  ++writes;if(deny)return {};
  if(hash==h::component_add||hash==h::component_remove){check(args.size()==3&&a[1]==catalog_weapon&&a[2]==456,"attachment ABI");attachment=hash==h::component_add;}
  else if(hash==h::set_weapon_tint){check(args.size()==3&&a[1]==catalog_weapon,"tint ABI");tint=a[2];}
  else if(hash==h::entity_velocity_set){check(args.size()==4&&a[0]==10&&a[1]==0&&a[2]==0,"launch ABI");launch=std::bit_cast<float>(uint32_t(a[3]));}
  else if(hash==h::set_armour){check(args.size()==2,"armour args");armour=a[1];}
  else if(hash==h::restore_stamina){check(args.size()==2&&a[1]==v_player::fc(1.f),"stamina args");stamina=100;}
  else if(hash==h::set_ragdoll)rag=a[1];else if(hash==h::set_wanted)wanted=a[1];else if(hash==h::set_component){check(args.size()==5,"component args");draw=a[2];tex=a[3];}
  else if(hash==h::set_ped_camera)ped_camera=a[0];else if(hash==h::set_vehicle_camera)vehicle_camera=a[0];else if(hash==h::set_ammo){if(a[1]==catalog_weapon)stock=a[2];else{check(a[1]==weapon,"weapon identity");ammo=a[2];}}
  else if(hash==h::weapon_grant){check(args.size()==5&&a[1]==catalog_weapon&&a[2]==0,"grant ABI");owned=true;}else if(hash==h::weapon_remove){check(args.size()==2&&a[1]==catalog_weapon,"remove ABI");owned=false;stock=0;}
  else if(hash==h::run)run=std::bit_cast<float>(uint32_t(a[1]));else if(hash==h::swim)swim=std::bit_cast<float>(uint32_t(a[1]));else if(hash==h::scenario){check(args.size()==4&&a[1]!=0,"scenario args");in_scenario=true;}else if(hash==h::clear_tasks)in_scenario=false;
  else if(hash!=h::apply_wanted&&hash!=h::clean&&hash!=h::dry)return {};
  return out(0);
 }
};
template<class Base> void test(){Mock<Base> n;GameSnapshot s;v_player::sample(n,s,10,0);check(s.armour==20&&s.max_armour==100&&s.stamina_percent==30&&s.ragdoll_available&&s.wanted_write&&s.clothing_write,"snapshot capabilities");
 auto run=[&](PlayerAction a){return v_player::execute(n,a,s,10,0,&s);};
 check(run({ActionKind::SetArmour,false,100})&&n.armour==100,"armour readback");check(run({ActionKind::RestoreStamina})&&n.stamina==100,"stamina readback");check(run({ActionKind::Ragdoll,false})&&!n.rag,"ragdoll readback");check(run({ActionKind::SetWantedLevel,false,4})&&n.wanted==4,"wanted readback");check(run({ActionKind::CleanPlayer}),"clean dispatch");
 check(run({ActionKind::InspectClothing,false,2})&&s.clothing[2].drawable==1,"inspect slot");check(run({ActionKind::SetClothingComponent,false,2,2,1})&&s.clothing[2].drawable==2&&s.clothing[2].texture==1,"clothing readback");check(run({ActionKind::SetRunMultiplier,false,1.4f})&&n.run==1.4f,"run multiplier");check(run({ActionKind::SetSwimMultiplier,false,1.3f})&&n.swim==1.3f,"swim multiplier");
 for(const auto& a:v_player::activities::activities)if(a.kind==v_player::activities::ActivityKind::Scenario){auto req=v_player::scenario_request({AnimationActionKind::PlayScenario,v_player::scenario_hash(a.identifier)});check(req&&run(*req)&&n.in_scenario,"known scenario");break;}
 check(run({ActionKind::StopScenario})&&!n.in_scenario,"stop scenario");check(!v_player::scenario_request({AnimationActionKind::PlayScenario,0}),"unknown scenario refused");check(run({ActionKind::SetPedCamera,false,4})&&n.ped_camera==4,"ped first person");check(run({ActionKind::SetVehicleCamera,false,2})&&n.vehicle_camera==2,"vehicle camera");PlayerAction ammo{ActionKind::SetCurrentAmmo,false,150};ammo.target_hash=n.weapon;check(run(ammo)&&n.ammo==150,"ammo readback");n.weapon=124;check(!run(ammo),"changed weapon rejected");
 PlayerAction inv{ActionKind::InspectWeapon};inv.target_hash=n.catalog_weapon;check(run(inv)&&s.inspected_weapon.hash==n.catalog_weapon&&!s.inspected_weapon.owned,"unowned inspection");
 inv.kind=ActionKind::RefillSelectedWeapon;check(!run(inv),"unowned refill refused");inv.kind=ActionKind::GrantWeapon;check(run(inv)&&n.owned&&s.inspected_weapon.owned&&s.inspected_weapon.capacity==120,"grant readback");
 PlayerAction comp{ActionKind::SetWeaponComponent,true};comp.target_hash=n.catalog_weapon;comp.component_hash=456;check(run(comp)&&n.attachment&&s.inspected_component.installed,"attachment installed");comp.on=false;check(run(comp)&&!n.attachment,"attachment removed");comp.component_hash=789;check(!run(comp),"incompatible attachment rejected");
 PlayerAction tint{ActionKind::SetWeaponTint,false,3};tint.target_hash=n.catalog_weapon;check(run(tint)&&n.tint==3,"tint readback");tint.x=8;check(!run(tint),"tint bounds");
 PlayerAction load{ActionKind::ApplyLoadout};load.loadout.count=1;auto& w=load.loadout.weapons[0];w.hash=n.catalog_weapon;w.ammo=40;w.tint=2;w.count=1;w.components[0]=456;check(run(load)&&n.stock==40&&n.tint==2&&n.attachment,"loadout restored");w.components[0]=789;auto prior=n.writes;check(!run(load)&&n.writes==prior,"loadout incompatible preflight");w.components[0]=456;
 v_player::LoadoutLibrary library,restored;check(library.put("Local","preset",load.loadout),"loadout store");std::stringstream storage;check(library.save(storage)&&restored.load(storage)&&restored.find("Local","preset")->value==load.loadout,"loadout round trip");
 s.health=100;check(run({ActionKind::LaunchPlayer,false,8.f})&&n.launch==8.f,"launch player");s.in_vehicle=true;check(!run({ActionKind::LaunchPlayer,false,8.f}),"mounted launch blocked");s.in_vehicle=false;
 inv.kind=ActionKind::RefillSelectedWeapon;check(run(inv)&&n.stock==120&&s.inspected_weapon.ammo==120,"selected refill readback");inv.kind=ActionKind::RemoveWeapon;check(run(inv)&&!n.owned&&!s.inspected_weapon.owned,"remove readback");
 inv.target_hash=0;check(!run(inv),"unknown weapon refused");const auto writes=n.writes;
 check(!run({ActionKind::SetClothingComponent,false,2,3,0})&&!run({ActionKind::SetClothingComponent,false,2,1,2})&&!run({ActionKind::SetArmour,false,101})&&!run({ActionKind::SetWantedLevel,false,6})&&!run({ActionKind::SetRunMultiplier,false,2})&&n.writes==writes,"invalid parameters never write");
 n.deny=true;check(!run({ActionKind::SetArmour,false,20}),"failed native not confirmed");n.supported=false;GameSnapshot missing;v_player::sample(n,missing,10,0);check(!missing.clothing_write&&!missing.armour_write&&!missing.wanted_write,"missing native capability");}
int main(){test<legacy::NativePort>();test<enhanced::NativePort>();for(auto hash:{h::armour,h::set_armour,h::max_armour,h::stamina,h::restore_stamina,h::ragdoll,h::set_ragdoll,h::clean,h::dry,h::wanted_cap,h::set_wanted,h::apply_wanted,h::drawable,h::texture,h::draw_count,h::texture_count,h::set_component,h::palette,h::valid_component,h::run,h::swim,h::scenario,h::clear_tasks,h::using_scenario,h::ped_camera,h::set_ped_camera,h::vehicle_camera,h::set_vehicle_camera,h::weapon,h::ammo,h::set_ammo,h::valid_weapon,h::weapon_owned,h::weapon_grant,h::weapon_remove,h::weapon_max_ammo,h::component_compatible,h::component_owned,h::component_add,h::component_remove,h::weapon_tint_count,h::weapon_tint,h::set_weapon_tint,h::entity_velocity_set}){bool a=false,b=false;for(auto e:legacy::native_lookup)if(e.original==hash)a=true;for(auto e:enhanced::native_lookup)if(e.original==hash)b=true;check(a&&b,"both native maps contain hash");}std::cout<<"GTA V player expansion mock tests passed\n";}
