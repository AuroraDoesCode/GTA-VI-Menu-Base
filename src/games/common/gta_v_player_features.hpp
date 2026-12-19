#pragma once
#include "core/game_api.hpp"
#include "games/common/gta_v_tattoo_library.hpp"
#include "games/common/gta_v_loadout_library.hpp"
#include "games/gta_v_enhanced/features/player/activity_catalog.hpp"
#include <bit>
#include <cmath>
#include <optional>
#include <initializer_list>
namespace aurora::v_player {
namespace h {
inline constexpr uint64_t component_compatible=0x5CEE3DF569CECAB0ULL,component_owned=0xC593212475FAE340ULL,component_add=0xD966D51AA5B28BB9ULL,component_remove=0x1E8BE90C74FB4C09ULL,weapon_tint_count=0x5DCF6C5CAB2E9BF7ULL,weapon_tint=0x2B9EEDC07BD06B9FULL,set_weapon_tint=0x50969B9B89ED5738ULL,entity_velocity_set=0x1C99BB7B6E96D16FULL;
inline constexpr uint64_t weapon_owned=0x8DECB02F88F428BCULL,weapon_grant=0xBF0FD6E56C964FCBULL,weapon_remove=0x4899CB088EDF59B8ULL,weapon_max_ammo=0xDC16122C7A20C933ULL;
inline constexpr uint64_t head_blend=0x9414E18B9434C2FEULL,overlay_tint=0x497BF74A7B9CB952ULL,makeup_count=0xD1F7CA1535D22818ULL,tattoo_add=0x5F5D1665E352A839ULL,tattoo_zone=0x9FD452BFBE7A7A8BULL,tattoo_clear=0xE3B27E70CEAB9F0CULL;
inline constexpr uint64_t stat_get_int=0x767FBC2AC802EF3DULL,stat_set_int=0xB3271D7AB655B441ULL;
inline constexpr uint64_t prop=0x898CC20EA75BACD8ULL,prop_tex=0xE131A28626F81AB2ULL,prop_count=0x5FAF9754E789FB47ULL,prop_tex_count=0xA6E7F1CEB523E171ULL,set_prop=0x93376B65A266EB5FULL,clear_prop=0x0943E5B8E078E76EULL;
inline constexpr uint64_t model_in_cd=0x35B9E0803292B641ULL,model_valid=0xC0296A2EDF545E92ULL,model_ped=0x75816577FEA6DAD5ULL,request_model=0x963D27A58DF860ACULL,model_loaded=0x98A4EB5D89A0C952ULL,release_model=0xE532F5D78798DAABULL,set_model=0x00A1CADD00108836ULL;
inline constexpr uint64_t dict_exists=0x2DA49C3B79856961ULL,request_dict=0xD3BD40951412FEF6ULL,dict_loaded=0xD031A9162D01088CULL,release_dict=0xF66A602F829E2A06ULL,play_clip=0xEA47FE3719165B94ULL,stop_clip=0x97FF36A1D40EA00AULL;
inline constexpr uint64_t request_walk=0x6EA47DAE7FAD0EEDULL,walk_loaded=0xC4EA073D86FB29B0ULL,release_walk=0x16350528F93024B3ULL,set_walk=0xAF8A94EDE7712BEFULL,reset_walk=0xAA74EC0CB0AAEA2CULL;
inline constexpr uint64_t set_hair=0x4CFFC65454C93A49ULL,set_overlay=0x48F44967FA05CC1EULL,overlay_count=0xCF1CE768BB43480EULL;
inline constexpr uint64_t set_face=0x71A5C1DBA060049EULL,set_eye=0x50B56988B170AFDFULL,get_eye=0x76BBA2CEE66D47E9ULL;
inline constexpr uint64_t hair_count=0xE5C0CF872C2AD150ULL,ped_id=0xD80958FC74E988A6ULL,entity_model=0x9F47B058362C84B5ULL;
inline constexpr uint64_t ped_camera=0x8D4D46230B2C353AULL,set_ped_camera=0x5A4F9EDF1673F704ULL,vehicle_camera=0xA4FF579AC0E3AAAEULL,set_vehicle_camera=0xAC253D7842768F48ULL,weapon=0x0A6DB4965674D243ULL,ammo=0x015A522136D7F951ULL,set_ammo=0x14E56BC5B5DB6A19ULL,valid_weapon=0x937C71165CF334B3ULL;
inline constexpr uint64_t run=0x6DB47AA77FD94E09ULL,swim=0xA91C6F0FF7D16A13ULL,scenario=0x142A02425FF02BD9ULL,clear_tasks=0xE1EF3C1216AFF2CDULL,using_scenario=0x57AB4A3080F85143ULL;
inline constexpr uint64_t armour=0x9483AF821605B1D8ULL,set_armour=0xCEA04D83135264CCULL,max_armour=0x92659B4CE1863CB3ULL,stamina=0x3F9F16F8E65A7ED7ULL,restore_stamina=0xA352C1B864CAFD33ULL,ragdoll=0x128F79EDCECE4FD5ULL,set_ragdoll=0xB128377056A54E2AULL,clean=0x8FE22675A5A45817ULL,dry=0x9C720776DAA43E7EULL,wanted=0xE28E54788CE8F12DULL,wanted_cap=0x462E0DB9B137DC5FULL,set_wanted=0x39FF19C64EF7DA5BULL,apply_wanted=0xE0A7D1E497FFCD6FULL;
inline constexpr uint64_t drawable=0x67F3780DD425D4FCULL,texture=0x04A355E041E004E6ULL,draw_count=0x27561561732A7842ULL,texture_count=0x8F7156A3142A6BADULL,set_component=0x262B14F48D29DE80ULL,palette=0xE3DD5F2A84B42281ULL,valid_component=0xE825F6B6CEA7671DULL;
}
inline uint64_t fc(float f){return std::bit_cast<uint32_t>(f);}
template<class N> std::optional<int> integer(N& n,uint64_t hash,std::initializer_list<uint64_t> a={}){auto r=n.invoke(hash,a);if(!r)return {};return std::bit_cast<int32_t>(uint32_t((*r)[0]));}
template<class N> std::optional<float> real(N& n,uint64_t hash,std::initializer_list<uint64_t> a={}){auto r=n.invoke(hash,a);if(!r)return {};auto f=std::bit_cast<float>(uint32_t((*r)[0]));return std::isfinite(f)?std::optional<float>{f}:std::nullopt;}
template<class N> bool have(N& n,std::initializer_list<uint64_t> hashes){for(auto h:hashes)if(!n.player_native_available(h))return false;return true;}
inline bool whole(float v,float lo,float hi){return std::isfinite(v)&&v>=lo&&v<=hi&&std::floor(v)==v;}
namespace activities=enhanced::features::player;
constexpr uint32_t scenario_hash(std::string_view name){uint32_t h=0;for(unsigned char c:name){if(c>='A'&&c<='Z')c+=32;h+=c;h+=h<<10;h^=h>>6;}h+=h<<3;h^=h>>11;h+=h<<15;return h;}
inline std::optional<PlayerAction> scenario_request(AnimationAction a){if(a.kind==AnimationActionKind::Stop)return PlayerAction{ActionKind::StopScenario};if(a.kind!=AnimationActionKind::PlayScenario)return {};for(unsigned i=0;i<activities::activities.size();++i){const auto& x=activities::activities[i];if(x.kind==activities::ActivityKind::Scenario&&scenario_hash(x.identifier)==a.scenario_hash)return PlayerAction{ActionKind::PlayScenario,false,float(i)};}return {};}
inline uint32_t story_cash_stat(uint32_t model){switch(model){case scenario_hash("player_zero"):return scenario_hash("SP0_TOTAL_CASH");case scenario_hash("player_one"):return scenario_hash("SP1_TOTAL_CASH");case scenario_hash("player_two"):return scenario_hash("SP2_TOTAL_CASH");default:return 0;}}
template<class N> std::optional<int> cash(N& n,uint32_t model){const auto stat=story_cash_stat(model);if(!stat||!have(n,{h::stat_get_int}))return {};int value=-1;auto r=integer(n,h::stat_get_int,{stat,reinterpret_cast<uintptr_t>(&value),uint64_t(uint32_t(-1))});if(r!=1||value<0)return {};return value;}

inline int overlay_type(int slot){switch(slot){case 1:case 2:case 10:return 1;case 4:case 5:case 8:return 2;default:return 0;}}
inline bool handles(ActionKind k){switch(k){case ActionKind::LaunchPlayer:case ActionKind::InspectWeaponComponent:case ActionKind::SetWeaponComponent:case ActionKind::SetWeaponTint:case ActionKind::ApplyLoadout:case ActionKind::ApplyTattooSet:case ActionKind::InspectWeapon:case ActionKind::GrantWeapon:case ActionKind::RemoveWeapon:case ActionKind::RefillSelectedWeapon:case ActionKind::SetHeritage:case ActionKind::SetOverlayTint:case ActionKind::ApplyTattoo:case ActionKind::ClearTattoos:case ActionKind::SetStoryCash:case ActionKind::SetFaceFeature:case ActionKind::SetEyeColour:case ActionKind::CaptureOutfit:case ActionKind::ApplyOutfit:case ActionKind::SetHairTint:case ActionKind::SetHeadOverlay:case ActionKind::SetArmour:case ActionKind::RestoreStamina:case ActionKind::SetWantedLevel:case ActionKind::Ragdoll:case ActionKind::CleanPlayer:case ActionKind::SetClothingComponent:case ActionKind::InspectClothing:case ActionKind::SetRunMultiplier:case ActionKind::SetSwimMultiplier:case ActionKind::PlayScenario:case ActionKind::StopScenario:case ActionKind::SetPedCamera:case ActionKind::SetVehicleCamera:case ActionKind::SetCurrentAmmo:return true;default:return false;}}
inline bool catalogued_weapon(uint32_t hash){if(!hash)return false;for(auto name:weapon_names)if(scenario_hash(name)==hash)return true;return false;}
inline bool valid(PlayerAction a,const GameSnapshot& s){switch(a.kind){
case ActionKind::LaunchPlayer:return s.launch_player_available&&!s.in_vehicle&&s.health>0&&std::isfinite(a.x)&&a.x>=2.f&&a.x<=15.f;
case ActionKind::InspectWeaponComponent:case ActionKind::SetWeaponComponent:return s.weapon_customization_available&&catalogued_weapon(a.target_hash)&&a.component_hash;
case ActionKind::SetWeaponTint:return s.weapon_customization_available&&catalogued_weapon(a.target_hash)&&whole(a.x,0,255);
case ActionKind::ApplyLoadout:if(!s.weapon_customization_available||!LoadoutCodec::valid(a.loadout))return false;for(unsigned i=0;i<a.loadout.count;++i)if(!catalogued_weapon(a.loadout.weapons[i].hash))return false;return true;
case ActionKind::InspectWeapon:case ActionKind::GrantWeapon:case ActionKind::RemoveWeapon:case ActionKind::RefillSelectedWeapon:return s.weapon_inventory_available&&catalogued_weapon(a.target_hash);
case ActionKind::SetHeritage:return s.heritage_available&&!s.in_vehicle&&!s.player_stream_busy&&appearance::valid(a.heritage);
case ActionKind::SetOverlayTint:{if(!s.overlay_tint_available||s.in_vehicle||s.player_stream_busy||!whole(a.x,0,12))return false;int type=overlay_type(int(a.x));int count=type==1?s.hair_tint_count:type==2?s.makeup_tint_count:0;return count>0&&whole(a.y,0,float(count-1))&&whole(a.z,0,float(count-1));}
case ActionKind::ApplyTattooSet:return s.tattoo_available&&!s.in_vehicle&&!s.player_stream_busy&&a.tattoo_set.model==s.model&&valid_tattoo_set(a.tattoo_set);
case ActionKind::ApplyTattoo:return s.tattoo_available&&!s.in_vehicle&&!s.player_stream_busy&&whole(a.x,0,float(tattoos.size()-1))&&!tattoo_overlay(tattoos[unsigned(a.x)],s.model).empty();
case ActionKind::ClearTattoos:return s.tattoo_clear_available&&!s.in_vehicle&&!s.player_stream_busy;case ActionKind::SetStoryCash:return s.story_cash_write&&a.amount>=0&&a.amount<=2000000000&&story_cash_stat(s.model)!=0;case ActionKind::SetFaceFeature:return s.face_feature_available&&!s.in_vehicle&&whole(a.x,0,19)&&std::isfinite(a.y)&&a.y>=-1&&a.y<=1;case ActionKind::SetEyeColour:return s.eye_colour_available&&!s.in_vehicle&&whole(a.x,0,31);case ActionKind::CaptureOutfit:return s.outfit_available&&!s.in_vehicle;case ActionKind::ApplyOutfit:return s.outfit_available&&!s.in_vehicle&&a.outfit.model==s.model&&appearance::valid(a.outfit);case ActionKind::SetHairTint:return s.hair_tint_available&&!s.in_vehicle&&whole(a.x,0,float(s.hair_tint_count-1))&&whole(a.y,0,float(s.hair_tint_count-1));case ActionKind::SetHeadOverlay:return s.head_overlay_available&&!s.in_vehicle&&whole(a.x,0,12)&&whole(a.y,0,255)&&std::isfinite(a.z)&&a.z>=0&&a.z<=1;case ActionKind::SetArmour:return s.armour_write&&whole(a.x,0,float(s.max_armour));case ActionKind::RestoreStamina:return s.stamina_write;case ActionKind::SetWantedLevel:return s.wanted_write&&whole(a.x,0,float(s.wanted_cap));case ActionKind::Ragdoll:return s.ragdoll_available;case ActionKind::CleanPlayer:return s.clean_available;case ActionKind::SetPedCamera:return s.ped_camera_write&&whole(a.x,0,4)&&a.x!=3;case ActionKind::SetVehicleCamera:return s.vehicle_camera_write&&whole(a.x,0,4)&&a.x!=3;case ActionKind::SetCurrentAmmo:return s.current_ammo_write&&a.target_hash==s.current_weapon&&whole(a.x,0,9999);case ActionKind::SetRunMultiplier:return s.run_multiplier_write&&std::isfinite(a.x)&&a.x>=1.f&&a.x<=1.49f;case ActionKind::SetSwimMultiplier:return s.swim_multiplier_write&&std::isfinite(a.x)&&a.x>=1.f&&a.x<=1.49f;case ActionKind::PlayScenario:return s.scenario_playback_available&&!s.in_vehicle&&whole(a.x,0,float(activities::activities.size()-1))&&activities::activities[unsigned(a.x)].kind==activities::ActivityKind::Scenario;case ActionKind::StopScenario:return s.animation_stop_available&&!s.in_vehicle;case ActionKind::InspectClothing:return s.clothing_write&&whole(a.x,0,11);case ActionKind::SetClothingComponent:return s.clothing_write&&whole(a.x,0,11)&&whole(a.y,0,4095)&&whole(a.z,0,4095);default:return false;}}
inline bool unconfirmed(ActionKind k){return k==ActionKind::LaunchPlayer||k==ActionKind::ApplyTattooSet||k==ActionKind::SetHeritage||k==ActionKind::SetOverlayTint||k==ActionKind::ApplyTattoo||k==ActionKind::ClearTattoos||k==ActionKind::SetFaceFeature||k==ActionKind::SetHairTint||k==ActionKind::SetHeadOverlay||k==ActionKind::CleanPlayer||k==ActionKind::SetRunMultiplier||k==ActionKind::SetSwimMultiplier||k==ActionKind::PlayScenario||k==ActionKind::StopScenario;}
template<class N> void sample(N& n,GameSnapshot& s,uint64_t p,uint64_t id){
 if(have(n,{h::armour,h::max_armour})){auto a=integer(n,h::armour,{p}),m=integer(n,h::max_armour,{id});if(a&&m&&*a>=0&&*m>0&&*m<=10000&&*a<=*m){s.armour=*a;s.max_armour=*m;s.armour_write=have(n,{h::set_armour});}}
 if(have(n,{h::stamina})){auto a=real(n,h::stamina,{id});if(a&&*a>=0&&*a<=100){s.stamina_percent=*a;s.stamina_write=have(n,{h::restore_stamina});}}
 if(have(n,{h::ragdoll,h::set_ragdoll})){auto a=integer(n,h::ragdoll,{p});if(a&&(*a==0||*a==1)){s.ragdoll_available=true;s.ragdoll_allowed=*a!=0;}}
 if(have(n,{h::wanted_cap})){auto a=integer(n,h::wanted_cap);if(a&&*a>=0&&*a<=5){s.wanted_cap=*a;s.wanted_cap_available=true;s.wanted_write=have(n,{h::set_wanted,h::apply_wanted});}}
 s.weapon_inventory_available=have(n,{h::weapon_owned,h::weapon_grant,h::weapon_remove,h::weapon_max_ammo,h::ammo,h::set_ammo,h::valid_weapon});
 s.weapon_customization_available=s.weapon_inventory_available&&have(n,{h::component_compatible,h::component_owned,h::component_add,h::component_remove,h::weapon_tint_count,h::weapon_tint,h::set_weapon_tint});
 s.launch_player_available=have(n,{h::entity_velocity_set});
 s.clean_available=have(n,{h::clean,h::dry});
 s.run_multiplier_write=have(n,{h::run});s.swim_multiplier_write=have(n,{h::swim});
 s.scenario_playback_available=have(n,{h::scenario});s.animation_stop_available=have(n,{h::using_scenario,h::clear_tasks});
 if(have(n,{h::ped_camera,h::set_ped_camera})){auto x=integer(n,h::ped_camera);if(x&&*x>=0&&*x<=4){s.ped_camera=*x;s.ped_camera_write=true;}}
 if(have(n,{h::vehicle_camera,h::set_vehicle_camera})){auto x=integer(n,h::vehicle_camera);if(x&&*x>=0&&*x<=4){s.vehicle_camera=*x;s.vehicle_camera_write=true;}}
 if(have(n,{h::weapon,h::ammo,h::valid_weapon})){auto w=integer(n,h::weapon,{p});if(w&&uint32_t(*w)!=0xA2719263u&&uint32_t(*w)!=0&&integer(n,h::valid_weapon,{uint32_t(*w)})==1){auto a=integer(n,h::ammo,{p,uint32_t(*w)});if(a&&*a>=0&&*a<=100000){s.current_weapon=uint32_t(*w);s.current_ammo=*a;s.current_ammo_write=have(n,{h::set_ammo});}}}
 if(const auto balance=cash(n,s.model)){s.story_cash_dollars=*balance;s.story_cash_write=have(n,{h::stat_set_int});}
 s.clothing_write=have(n,{h::drawable,h::texture,h::draw_count,h::texture_count,h::palette,h::valid_component,h::set_component});
 s.outfit_available=s.clothing_write&&have(n,{h::prop,h::prop_tex,h::prop_count,h::prop_tex_count,h::set_prop,h::clear_prop});
 s.model_change_available=have(n,{h::model_in_cd,h::model_valid,h::model_ped,h::request_model,h::model_loaded,h::release_model,h::set_model,h::ped_id,h::entity_model});
 s.clip_available=have(n,{h::dict_exists,h::request_dict,h::dict_loaded,h::release_dict,h::play_clip,h::stop_clip});
 s.walk_available=have(n,{h::request_walk,h::walk_loaded,h::release_walk,h::set_walk,h::reset_walk});
 const bool freemode=s.model==0x705E61F2u||s.model==0x9C9EFFD8u;
 if(freemode&&have(n,{h::hair_count,h::set_hair})){auto count=integer(n,h::hair_count);if(count&&*count>0&&*count<=256){s.hair_tint_count=*count;s.hair_tint_available=true;}}
 s.head_overlay_available=freemode&&have(n,{h::set_overlay,h::overlay_count});
 s.heritage_available=freemode&&have(n,{h::head_blend});
 s.overlay_tint_available=freemode&&have(n,{h::overlay_tint});
 if(s.overlay_tint_available&&have(n,{h::makeup_count})){auto c=integer(n,h::makeup_count);if(c&&*c>0&&*c<=256)s.makeup_tint_count=*c;}
 if(s.overlay_tint_available&&!s.hair_tint_count&&have(n,{h::hair_count})){auto c=integer(n,h::hair_count);if(c&&*c>0&&*c<=256)s.hair_tint_count=*c;}
 s.tattoo_available=freemode&&have(n,{h::tattoo_zone,h::tattoo_add});
 s.tattoo_clear_available=freemode&&have(n,{h::tattoo_clear});
 s.face_feature_available=freemode&&have(n,{h::set_face});
 if(freemode&&have(n,{h::get_eye,h::set_eye})){auto eye=integer(n,h::get_eye,{p});if(eye&&*eye>=0&&*eye<=31){s.eye_colour=*eye;s.eye_colour_available=true;}}
}
template<class N> bool inspect(N& n,uint64_t p,unsigned slot,GameSnapshot* result){
 auto d=integer(n,h::drawable,{p,slot}),t=integer(n,h::texture,{p,slot}),c=integer(n,h::draw_count,{p,slot}),pal=integer(n,h::palette,{p,slot});
 if(!d||!t||!c||!pal||*d<0||*d>=*c||*c>4096||*t<0||*t>4095||*pal<0||*pal>3)return false;
 if(result)result->clothing[slot]={*d,*t,*c,*pal};return true;
}

template<class N> std::optional<appearance::Outfit> capture(N& n,uint64_t p,uint32_t model){
 appearance::Outfit o;o.model=model;
 for(unsigned i=0;i<o.components.size();++i){auto d=integer(n,h::drawable,{p,i}),t=integer(n,h::texture,{p,i}),pal=integer(n,h::palette,{p,i});if(!d||!t||!pal)return {};o.components[i]={*d,*t,*pal};}
 for(unsigned i=0;i<o.props.size();++i){auto d=integer(n,h::prop,{p,i,0});if(!d||*d< -1)return {};if(*d==-1)continue;auto t=integer(n,h::prop_tex,{p,i});if(!t)return {};o.props[i]={*d,*t};}
 return appearance::valid(o)?std::optional{o}:std::nullopt;
}
template<class N> bool apply_outfit(N& n,uint64_t p,const appearance::Outfit& target,uint32_t model,GameSnapshot* result){
 if(target.model!=model||!appearance::valid(target))return false;
 auto before=capture(n,p,model);if(!before)return false;
 auto desired=target;if(!desired.include_hair)desired.components[2]=before->components[2];

 for(unsigned i=0;i<desired.components.size();++i){const auto c=desired.components[i];if(c==before->components[i])continue;auto dc=integer(n,h::draw_count,{p,i}),tc=integer(n,h::texture_count,{p,i,uint64_t(c.drawable)});if(!dc||!tc||c.drawable>=*dc||c.texture>=*tc||integer(n,h::valid_component,{p,i,uint64_t(c.drawable),uint64_t(c.texture)})!=1)return false;}
 for(unsigned i=0;i<desired.props.size();++i){const auto c=desired.props[i];if(c==before->props[i]||c.drawable==-1)continue;auto dc=integer(n,h::prop_count,{p,i}),tc=integer(n,h::prop_tex_count,{p,i,uint64_t(c.drawable)});if(!dc||!tc||c.drawable>=*dc||c.texture>=*tc)return false;}
 if(result){result->captured_outfit={};result->clothing={};}
 for(unsigned i=0;i<desired.components.size();++i){const auto c=desired.components[i];if(c==before->components[i])continue;if(!n.invoke(h::set_component,{p,i,uint64_t(c.drawable),uint64_t(c.texture),uint64_t(c.palette)}))return false;}
 for(unsigned i=0;i<desired.props.size();++i){const auto c=desired.props[i];if(c==before->props[i])continue;if(c.drawable<0){if(!n.invoke(h::clear_prop,{p,i,0}))return false;desired.props[i].texture=0;}else if(!n.invoke(h::set_prop,{p,i,uint64_t(c.drawable),uint64_t(c.texture),1,0}))return false;}
 auto after=capture(n,p,model);if(!after)return false;if(result)result->captured_outfit=*after;desired.include_hair=true;return *after==desired;
}
template<class N> std::optional<WeaponReadback> inspect_weapon(N& n,uint64_t ped,uint32_t hash){
 if(integer(n,h::valid_weapon,{hash})!=1)return {};
 const auto owned=integer(n,h::weapon_owned,{ped,hash,0});if(!owned||(*owned!=0&&*owned!=1))return {};
 WeaponReadback w{hash,*owned==1};if(!w.owned)return w;
 const auto ammo=integer(n,h::ammo,{ped,hash});if(!ammo||*ammo<0||*ammo>100000)return {};
 w.ammo=*ammo;int cap=-1;const auto ok=integer(n,h::weapon_max_ammo,{ped,hash,reinterpret_cast<uintptr_t>(&cap)});
 if(ok==1&&cap>=0&&cap<=100000)w.capacity=cap;
 if(have(n,{h::weapon_tint_count,h::weapon_tint})){auto count=integer(n,h::weapon_tint_count,{hash}),tint=integer(n,h::weapon_tint,{ped,hash});if(count&&*count>=0&&*count<=256&&tint&&*tint>=0&&*tint<*count){w.tint=*tint;w.tint_count=*count;}}
 return w;
}
template<class N> std::optional<WeaponComponentReadback> inspect_component(N& n,uint64_t p,uint32_t weapon,uint32_t component){
 auto w=inspect_weapon(n,p,weapon);if(!w||!w->owned)return {};
 auto compatible=integer(n,h::component_compatible,{weapon,component});if(!compatible||(*compatible!=0&&*compatible!=1))return {};
 WeaponComponentReadback c{weapon,component,*compatible==1,false};if(!c.compatible)return c;
 auto owned=integer(n,h::component_owned,{p,weapon,component});if(!owned||(*owned!=0&&*owned!=1))return {};c.installed=*owned==1;return c;
}
template<class N> bool apply_loadout(N& n,uint64_t p,const appearance::Loadout& l){

 for(unsigned i=0;i<l.count;++i){const auto& w=l.weapons[i];if(integer(n,h::valid_weapon,{w.hash})!=1)return false;
  if(w.tint>=0){auto c=integer(n,h::weapon_tint_count,{w.hash});if(!c||w.tint>=*c)return false;}
  for(unsigned j=0;j<w.count;++j)if(integer(n,h::component_compatible,{w.hash,w.components[j]})!=1)return false;
  auto before=inspect_weapon(n,p,w.hash);if(!before||(before->owned&&(before->capacity<0||w.ammo>before->capacity)))return false;
 }
 for(unsigned i=0;i<l.count;++i){const auto& w=l.weapons[i];auto before=inspect_weapon(n,p,w.hash);if(!before)return false;
  if(!before->owned&&!n.invoke(h::weapon_grant,{p,w.hash,0,0,0}))return false;
  for(unsigned j=0;j<w.count;++j){auto c=inspect_component(n,p,w.hash,w.components[j]);if(!c||!c->compatible)return false;if(!c->installed&&!n.invoke(h::component_add,{p,w.hash,w.components[j]}))return false;}
  if(w.tint>=0&&!n.invoke(h::set_weapon_tint,{p,w.hash,uint64_t(w.tint)}))return false;
  auto target=inspect_weapon(n,p,w.hash);if(!target||!target->owned||target->capacity<0||w.ammo>target->capacity||!n.invoke(h::set_ammo,{p,w.hash,uint64_t(w.ammo),0}))return false;
 }

 for(unsigned i=0;i<l.count;++i){const auto& w=l.weapons[i];
  auto after=inspect_weapon(n,p,w.hash);if(!after||!after->owned||after->ammo!=w.ammo||(w.tint>=0&&after->tint!=w.tint))return false;
  for(unsigned j=0;j<w.count;++j){auto c=inspect_component(n,p,w.hash,w.components[j]);if(!c||!c->installed)return false;}
 }
 return true;
}
template<class N> bool execute(N& n,PlayerAction a,const GameSnapshot& s,uint64_t p,uint64_t id,GameSnapshot* result=nullptr){
 if(!valid(a,s))return false;
 switch(a.kind){
 case ActionKind::LaunchPlayer:return bool(n.invoke(h::entity_velocity_set,{p,fc(0.f),fc(0.f),fc(a.x)}));
 case ActionKind::InspectWeaponComponent:case ActionKind::SetWeaponComponent:{
  if(result)result->inspected_component={};auto c=inspect_component(n,p,a.target_hash,a.component_hash);if(!c)return false;
  if(a.kind==ActionKind::SetWeaponComponent){if(!c->compatible)return false;if(c->installed!=a.on&&!n.invoke(a.on?h::component_add:h::component_remove,{p,a.target_hash,a.component_hash}))return false;c=inspect_component(n,p,a.target_hash,a.component_hash);if(!c||c->installed!=a.on)return false;}
  if(result)result->inspected_component=*c;return true;
 }
 case ActionKind::SetWeaponTint:{auto w=inspect_weapon(n,p,a.target_hash);if(!w||!w->owned||w->tint_count<=0||a.x>=w->tint_count||!n.invoke(h::set_weapon_tint,{p,a.target_hash,uint64_t(a.x)}))return false;auto after=inspect_weapon(n,p,a.target_hash);if(result&&after)result->inspected_weapon=*after;return after&&after->tint==int(a.x);}
 case ActionKind::ApplyLoadout:return apply_loadout(n,p,a.loadout);
 case ActionKind::InspectWeapon:case ActionKind::GrantWeapon:case ActionKind::RemoveWeapon:case ActionKind::RefillSelectedWeapon:{
  if(result)result->inspected_weapon={};auto w=inspect_weapon(n,p,a.target_hash);if(!w)return false;
  if(a.kind==ActionKind::GrantWeapon&&!w->owned){if(!n.invoke(h::weapon_grant,{p,a.target_hash,0,0,0}))return false;}
  if(a.kind==ActionKind::RemoveWeapon&&w->owned){if(!n.invoke(h::weapon_remove,{p,a.target_hash}))return false;}
  if(a.kind==ActionKind::RefillSelectedWeapon){if(!w->owned||w->capacity<0||!n.invoke(h::set_ammo,{p,a.target_hash,uint64_t(w->capacity),0}))return false;}
  auto after=inspect_weapon(n,p,a.target_hash);if(!after)return false;if(result)result->inspected_weapon=*after;
  if(a.kind==ActionKind::GrantWeapon)return after->owned;
  if(a.kind==ActionKind::RemoveWeapon)return !after->owned;
  if(a.kind==ActionKind::RefillSelectedWeapon)return after->owned&&after->ammo==w->capacity;
  return true;
 }
 case ActionKind::SetHeritage:{const auto& b=a.heritage;return bool(n.invoke(h::head_blend,{p,uint64_t(b.shape_first),uint64_t(b.shape_second),0,uint64_t(b.skin_first),uint64_t(b.skin_second),0,fc(b.shape_mix),fc(b.skin_mix),fc(0.f),0}));}
 case ActionKind::SetOverlayTint:{const auto type=overlay_type(int(a.x));auto c=integer(n,type==1?h::hair_count:h::makeup_count);if(!c||*c<=0||a.y>=*c||a.z>=*c)return false;return bool(n.invoke(h::overlay_tint,{p,uint64_t(a.x),uint64_t(type),uint64_t(a.y),uint64_t(a.z)}));}
 case ActionKind::ApplyTattooSet:{
  const auto& set=a.tattoo_set;


  for(unsigned i=0;i<set.count;++i){const auto& t=tattoos[set.indices[i]];auto zone=integer(n,h::tattoo_zone,{scenario_hash(t.collection),scenario_hash(tattoo_overlay(t,s.model))});if(!zone||*zone!=t.zone)return false;}
  for(unsigned i=0;i<set.count;++i){const auto& t=tattoos[set.indices[i]];if(!n.invoke(h::tattoo_add,{p,scenario_hash(t.collection),scenario_hash(tattoo_overlay(t,s.model))}))return false;}
  return true;
 }
 case ActionKind::ApplyTattoo:{const auto& t=tattoos[unsigned(a.x)];const auto collection=scenario_hash(t.collection),overlay=scenario_hash(tattoo_overlay(t,s.model));auto zone=integer(n,h::tattoo_zone,{collection,overlay});if(!zone||*zone!=t.zone)return false;return bool(n.invoke(h::tattoo_add,{p,collection,overlay}));}
 case ActionKind::ClearTattoos:return bool(n.invoke(h::tattoo_clear,{p}));
 case ActionKind::SetStoryCash:{auto before=cash(n,s.model);if(!before)return false;return integer(n,h::stat_set_int,{story_cash_stat(s.model),uint64_t(a.amount),1})==1&&cash(n,s.model)==a.amount;}
 case ActionKind::SetFaceFeature:return bool(n.invoke(h::set_face,{p,uint64_t(a.x),fc(a.y)}));
 case ActionKind::SetEyeColour:return n.invoke(h::set_eye,{p,uint64_t(a.x)})&&integer(n,h::get_eye,{p})==int(a.x);
 case ActionKind::CaptureOutfit:{if(result)result->captured_outfit={};auto o=capture(n,p,s.model);if(!o)return false;if(result)result->captured_outfit=*o;return true;}
 case ActionKind::ApplyOutfit:return apply_outfit(n,p,a.outfit,s.model,result);
 case ActionKind::SetHairTint:return bool(n.invoke(h::set_hair,{p,uint64_t(a.x),uint64_t(a.y)}));
 case ActionKind::SetHeadOverlay:{auto count=integer(n,h::overlay_count,{uint64_t(a.x)});if(!count||(a.y!=255&&a.y>=*count))return false;return bool(n.invoke(h::set_overlay,{p,uint64_t(a.x),uint64_t(a.y),fc(a.z)}));}
 case ActionKind::SetArmour:{auto m=integer(n,h::max_armour,{id});return m&&a.x<=*m&&n.invoke(h::set_armour,{p,uint64_t(a.x)})&&integer(n,h::armour,{p})==int(a.x);}
 case ActionKind::RestoreStamina:{if(!n.invoke(h::restore_stamina,{id,fc(1.f)}))return false;auto v=real(n,h::stamina,{id});return v&&*v>=99.f&&*v<=100.f;}
 case ActionKind::Ragdoll:return n.invoke(h::set_ragdoll,{p,uint64_t(a.on)})&&integer(n,h::ragdoll,{p})==int(a.on);
 case ActionKind::CleanPlayer:return bool(n.invoke(h::clean,{p}))&&bool(n.invoke(h::dry,{p}));
 case ActionKind::SetWantedLevel:{auto m=integer(n,h::wanted_cap);return m&&a.x<=*m&&n.invoke(h::set_wanted,{id,uint64_t(a.x),0})&&n.invoke(h::apply_wanted,{id,0})&&integer(n,h::wanted,{id})==int(a.x);}
 case ActionKind::SetPedCamera:return n.invoke(h::set_ped_camera,{uint64_t(a.x)})&&integer(n,h::ped_camera)==int(a.x);
 case ActionKind::SetVehicleCamera:return n.invoke(h::set_vehicle_camera,{uint64_t(a.x)})&&integer(n,h::vehicle_camera)==int(a.x);
 case ActionKind::SetCurrentAmmo:{auto w=integer(n,h::weapon,{p});if(!w||uint32_t(*w)!=a.target_hash||integer(n,h::valid_weapon,{a.target_hash})!=1)return false;return n.invoke(h::set_ammo,{p,a.target_hash,uint64_t(a.x),0})&&integer(n,h::ammo,{p,a.target_hash})==int(a.x);}
 case ActionKind::SetRunMultiplier:return bool(n.invoke(h::run,{id,fc(a.x)}));
 case ActionKind::SetSwimMultiplier:return bool(n.invoke(h::swim,{id,fc(a.x)}));
 case ActionKind::PlayScenario:{const auto name=activities::activities[unsigned(a.x)].identifier;return bool(n.invoke(h::scenario,{p,reinterpret_cast<uintptr_t>(name.data()),uint64_t(-1),1}));}
 case ActionKind::StopScenario:{const auto using_scenario=integer(n,h::using_scenario,{p});return using_scenario&&(*using_scenario==0||(*using_scenario==1&&bool(n.invoke(h::clear_tasks,{p}))));}
 case ActionKind::InspectClothing:return inspect(n,p,unsigned(a.x),result);
 case ActionKind::SetClothingComponent:{if(result)result->captured_outfit={};const auto slot=uint64_t(a.x),draw=uint64_t(a.y),tex=uint64_t(a.z);auto c=integer(n,h::draw_count,{p,slot}),t=integer(n,h::texture_count,{p,slot,draw}),pal=integer(n,h::palette,{p,slot});if(!c||!t||!pal||a.y>=*c||a.z>=*t||*pal<0||*pal>3||integer(n,h::valid_component,{p,slot,draw,tex})!=1)return false;return n.invoke(h::set_component,{p,slot,draw,tex,uint64_t(*pal)})&&integer(n,h::drawable,{p,slot})==int(draw)&&integer(n,h::texture,{p,slot})==int(tex)&&inspect(n,p,unsigned(slot),result);}
 default:return false;
 }
}
}
