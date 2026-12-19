#include "scripting/player_requests.hpp"
#include <iostream>
#include <cstdlib>
#include <limits>
using namespace aurora;
static void check(bool ok,const char* reason){if(!ok){std::cerr<<reason<<'\n';std::exit(1);}}
int main(){
 GameSnapshot s; s.player_valid=s.writes_enabled=true;s.health=100;s.model=0x705E61F2u;
 s.armour_write=true;s.max_armour=100;s.stamina_write=true;s.stamina_percent=50;s.outfit_available=true;s.model_change_available=true;s.clip_available=true;s.walk_available=true;s.face_feature_available=true;s.heritage_available=true;s.tattoo_available=true;s.tattoo_clear_available=true;s.overlay_tint_available=true;s.hair_tint_count=64;s.makeup_tint_count=32;
 auto allowed=[&](GameTarget t,PlayerAction a){return script_player::supported(t,s,a);};
 for(auto t:{GameTarget::GtaVLegacy,GameTarget::GtaVEnhanced}){
  check(allowed(t,{ActionKind::SetArmour,false,80}),"valid armour");check(!allowed(t,{ActionKind::SetArmour,false,101}),"armour bounds");
  check(allowed(t,{ActionKind::RestoreStamina}),"stamina");check(!allowed(t,{ActionKind::RestoreDeadEyeCore}),"no RDR2 core in GTA");
  check(allowed(t,{ActionKind::SetFaceFeature,false,2,.5f}),"face");check(!allowed(t,{ActionKind::SetFaceFeature,false,2,std::numeric_limits<float>::quiet_NaN()}),"nonfinite face");
  PlayerAction heritage{ActionKind::SetHeritage};check(allowed(t,heritage),"valid heritage");heritage.heritage.shape_mix=std::numeric_limits<float>::quiet_NaN();check(!allowed(t,heritage),"nonfinite heritage");
  check(allowed(t,{ActionKind::ApplyTattoo,false,0})&&!allowed(t,{ActionKind::ApplyTattoo,false,775}),"tattoo index bounds");
  check(allowed(t,{ActionKind::SetOverlayTint,false,4,31,31})&&!allowed(t,{ActionKind::SetOverlayTint,false,4,32,0}),"makeup palette bounds");
  PlayerAction model{ActionKind::ChangeModel};model.target_hash=123;check(allowed(t,model),"model");s.in_vehicle=true;check(!allowed(t,model),"in vehicle");s.in_vehicle=false;
  PlayerAction clip{ActionKind::PlayClip,false,0};clip.playback={true,2500,.5f,true};check(allowed(t,clip),"valid clip");clip.playback.duration_ms=0;check(!allowed(t,clip),"invalid duration");
  s.player_stream_busy=true;check(!allowed(t,model)&&allowed(t,{ActionKind::CancelPlayerStream}),"busy stream");s.player_stream_busy=false;
 }
 check(!allowed(GameTarget::GtaVI,{ActionKind::SetArmour,false,80}),"unsupported VI");
 s.current_ammo_write=true;s.current_weapon=123;PlayerAction a{ActionKind::SetCurrentAmmo,false,100};a.target_hash=123;check(allowed(GameTarget::Rdr2,a),"RDR2 ammo shared Lua request");a.target_hash=124;check(!allowed(GameTarget::Rdr2,a),"RDR2 mismatched weapon refused");
 s.core_write=true;s.attribute_cores={50,60,-1};check(allowed(GameTarget::Rdr2,{ActionKind::RestoreHealthCore})&&!allowed(GameTarget::Rdr2,{ActionKind::RestoreDeadEyeCore}),"individual core availability");
 s.attribute_rank_write=true;s.base_attribute_ranks={3,4,5};s.max_attribute_ranks={8,8,8};PlayerAction rank{ActionKind::SetAttributeRank,false,2};rank.amount=8;check(allowed(GameTarget::Rdr2,rank),"rank");rank.amount=9;check(!allowed(GameTarget::Rdr2,rank),"rank max");
 s.story_cash_write=true;s.story_cash_cents=500;PlayerAction cash{ActionKind::SetStoryCash};cash.amount=2000000000;check(allowed(GameTarget::Rdr2,cash),"integer cash");cash.amount=-1;check(!allowed(GameTarget::Rdr2,cash),"negative cash");
 appearance::Outfit o;o.model=s.model;o.props[0]={2,1};o.include_hair=false;o.components[4]={3,2,1};auto encoded=script_player::encode_outfit(o);auto decoded=script_player::decode_outfit(encoded);check(decoded&&*decoded==o,"outfit codec roundtrip");check(!script_player::decode_outfit(encoded+" garbage")&&!script_player::decode_outfit(encoded.substr(0,12))&&!script_player::decode_outfit(std::string(1025,'0')),"reject malformed outfits");
 PlayerAction outfit{ActionKind::ApplyOutfit};outfit.outfit=o;check(allowed(GameTarget::GtaVLegacy,outfit),"outfit model");outfit.outfit.model=42;check(!allowed(GameTarget::GtaVLegacy,outfit),"wrong outfit model");s.writes_enabled=false;check(!allowed(GameTarget::Rdr2,{ActionKind::RestoreHealthCore}),"unready rejected");
 std::cout<<"Player script request validation passed\n";
}
