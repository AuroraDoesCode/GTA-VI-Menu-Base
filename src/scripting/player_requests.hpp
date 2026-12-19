#pragma once
#include "games/common/gta_v_player_features.hpp"
#include "games/gta_v_enhanced/features/player/outfits.hpp"
#include <sstream>
#include <string>
namespace aurora::script_player {
inline bool supported(GameTarget target,const GameSnapshot& s,const PlayerAction& a){
 if(!s.player_valid||!s.writes_enabled||s.health<=0)return false;
 if(is_gta_v(target)){
  if(a.kind==ActionKind::CancelPlayerStream)return s.player_stream_busy;
  if(s.player_stream_busy)return false;
  switch(a.kind){
  case ActionKind::ChangeModel:return s.model_change_available&&!s.in_vehicle&&a.target_hash&&a.target_hash!=s.model;
  case ActionKind::PlayClip:case ActionKind::ApplyWalkingStyle:{
   if(s.in_vehicle||!v_player::whole(a.x,0,float(v_player::activities::activities.size()-1)))return false;
   const auto kind=v_player::activities::activities[unsigned(a.x)].kind;
   return a.kind==ActionKind::PlayClip?s.clip_available&&kind==v_player::activities::ActivityKind::Clip&&appearance::valid(a.playback):s.walk_available&&kind==v_player::activities::ActivityKind::Walk;
  }
  case ActionKind::StopClip:return s.clip_available&&!s.in_vehicle;
  case ActionKind::ResetWalkingStyle:return s.walk_available&&!s.in_vehicle;
  default:return v_player::handles(a.kind)&&v_player::valid(a,s);
  }
 }
 if(target==GameTarget::Rdr2){
  switch(a.kind){
  case ActionKind::SetCurrentAmmo:return s.current_ammo_write&&a.target_hash!=0&&a.target_hash==s.current_weapon&&v_player::whole(a.x,0,9999);
  case ActionKind::RestoreStamina:return s.stamina_write&&s.stamina_percent>=0;
  case ActionKind::RestoreHealthCore:case ActionKind::RestoreStaminaCore:case ActionKind::RestoreDeadEyeCore:{
   const unsigned slot=a.kind==ActionKind::RestoreHealthCore?0:a.kind==ActionKind::RestoreStaminaCore?1:2;
   return s.core_write&&s.attribute_cores[slot]>=0;
  }
  case ActionKind::SetAttributeRank:return s.attribute_rank_write&&v_player::whole(a.x,0,2)&&a.amount>=1&&s.base_attribute_ranks[unsigned(a.x)]>=0&&a.amount<=s.max_attribute_ranks[unsigned(a.x)];
  case ActionKind::SetStoryCash:return s.story_cash_write&&s.story_cash_cents>=0&&a.amount>=0&&a.amount<=2000000000;
  default:return false;
  }
 }
 return false;
}
inline std::string encode_outfit(const appearance::Outfit& o){
 if(!appearance::valid(o))return {};
 std::ostringstream out;enhanced::features::player::OutfitCodec::write(out,o);return out.str();
}
inline std::optional<appearance::Outfit> decode_outfit(std::string_view value){
 if(value.empty()||value.size()>1024||value.find('\0')!=std::string_view::npos)return {};
 std::istringstream in{std::string(value)};appearance::Outfit o;
 if(!enhanced::features::player::OutfitCodec::read(in,o))return {};
 in>>std::ws;if(!in.eof())return {};
 return o;
}
}
