#include "scripting/runtime.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <chrono>
#include <vector>
using namespace aurora;
struct Mock final:GamePort{
 GameTarget target=GameTarget::GtaVLegacy;GameSnapshot s{};std::vector<PlayerAction> requests;
 GameIdentity identity()const noexcept override{return {target,BackendKind::Native,"fixture"};}
 GameSnapshot snapshot()const noexcept override{return s;}
 bool request_mission_hash()noexcept override{return false;}
 bool request_player_action(PlayerAction a)noexcept override{requests.push_back(a);return true;}
};
int main(){
 auto root=std::filesystem::temp_directory_path()/("aurora-player-lua-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));std::filesystem::create_directories(root);
 Mock game;game.s.player_valid=game.s.writes_enabled=true;game.s.health=100;game.s.model=0x705E61F2u;game.s.armour_write=true;game.s.armour=50;game.s.max_armour=100;game.s.outfit_available=true;game.s.captured_outfit.model=game.s.model;game.s.clip_available=true;game.s.ped_camera_write=true;game.s.heritage_available=game.s.overlay_tint_available=game.s.tattoo_available=game.s.tattoo_clear_available=true;game.s.hair_tint_count=64;game.s.makeup_tint_count=32;
 auto run=[&](const char* script){std::ofstream(root/"test.lua")<<script;Scripts scripts(root,&game);if(scripts.load("test.lua"))return true;for(const auto& l:scripts.logs())std::cerr<<l<<'\n';return false;};
 bool ok=run(R"lua(
 assert(game.capabilities().armour and player.get().armour==50)
 assert(player.set_armour(80) and not player.set_armour(101))
 assert(not player.restore_dead_eye_core())
 assert(player.capture_outfit())
 local outfit=player.captured_outfit();assert(type(outfit)=='string' and player.apply_outfit(outfit,false))
 assert(not player.apply_outfit(outfit..' garbage'))
 local list=g_animations.catalog();assert(#list==245 and list[1].kind=='clip')
 assert(g_animations.play_clip(list[1].id,2500,0.5,false))
 assert(not g_animations.play_clip(1,0,0.5,false))
 assert(g_camera.set_ped_mode(4) and not g_camera.set_ped_mode(3))
 assert(player.set_heritage(1,2,3,4,0.25,0.75) and not player.set_heritage(46,0,0,0,0,0))
 assert(player.set_overlay_tint(4,12,14) and not player.set_overlay_tint(4,32,0))
 local tattoos=player.tattoo_catalog();assert(#tattoos>0 and tattoos[1].id==1 and tattoos[1].zone==0)
 assert(player.apply_tattoo(tattoos[1].id) and not player.apply_tattoo(776))
 assert(not player.clear_tattoos(false) and player.clear_tattoos(true))
 )lua")&&game.requests.size()==9&&game.requests[5].heritage.skin_second==4&&game.requests[7].kind==ActionKind::ApplyTattoo&&game.requests[8].kind==ActionKind::ClearTattoos&&game.requests[2].outfit.include_hair==false&&game.requests[3].playback.duration_ms==2500&&game.requests[3].playback.rate==.5f&&!game.requests[3].playback.loop;
 game.target=GameTarget::Rdr2;game.s.core_write=true;game.s.attribute_cores={50,60,70};game.s.story_cash_write=true;game.s.story_cash_cents=500;game.requests.clear();
 ok=ok&&run(R"lua(
 assert(player.get().attribute_cores[2]==60 and player.get().story_cash_cents==500)
 assert(player.restore_dead_eye_core() and player.set_story_cash_cents(123456789))
 assert(not player.set_story_cash_dollars(10) and #g_animations.catalog()==0 and not player.set_armour(30))
 )lua")&&game.requests.size()==2&&game.requests[1].amount==123456789;
 std::filesystem::remove_all(root);return ok?0:1;
}
