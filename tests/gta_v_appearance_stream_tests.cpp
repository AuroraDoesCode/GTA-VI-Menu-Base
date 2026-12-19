#include "games/gta_v_legacy/backend.hpp"
#include "games/common/gta_v_outfit_library.hpp"
#include "games/gta_v_enhanced/backend.hpp"
#include "games/gta_v_legacy/crossmap.hpp"
#include "games/gta_v_enhanced/crossmap.hpp"
#include <cstdlib>
#include <iostream>
using namespace aurora; namespace h=v_player::h;
static void check(bool ok,const char* why){if(!ok){std::cerr<<why<<'\n';std::exit(1);}}
template<class Port> struct Mock:Port {
 appearance::Outfit o{};bool supported=true,loaded=false;int changes=0,requests=0,releases=0,plays=0,stops=0,walks=0;uint32_t target=0;int eye=4,balance=500;int clip_duration=0,clip_flags=0;int tattoos_added=0,tattoos_cleared=0,decoration_zone=0,heritage_calls=0,tint_calls=0;float clip_rate=0;
 Mock(){o.model=0x705E61F2u;o.props[0]={1,0};}
 bool player_native_available(uint64_t)const noexcept override{return supported;}
 std::optional<std::array<uint64_t,3>> invoke(uint64_t hash,std::initializer_list<uint64_t> a,unsigned=1)noexcept override{
  auto p=a.begin();auto out=[](int x){return std::array<uint64_t,3>{uint32_t(x),0,0};};
  if(hash==h::stat_get_int){check(a.size()==3&&p[0]==v_player::story_cash_stat(o.model),"story cash read ABI");*reinterpret_cast<int*>(uintptr_t(p[1]))=balance;return out(1);}
  if(hash==h::stat_set_int){check(a.size()==3&&p[0]==v_player::story_cash_stat(o.model)&&p[2]==1,"story cash write ABI");balance=int(p[1]);return out(1);}
  if(hash==h::drawable)return out(o.components[p[1]].drawable);if(hash==h::texture)return out(o.components[p[1]].texture);if(hash==h::palette)return out(o.components[p[1]].palette);
  if(hash==h::draw_count||hash==h::prop_count)return out(5);if(hash==h::texture_count||hash==h::prop_tex_count)return out(3);if(hash==h::valid_component)return out(p[2]<5&&p[3]<3);
  if(hash==h::prop){check(a.size()==3,"prop get ABI");return out(o.props[p[1]].drawable);}if(hash==h::prop_tex)return out(o.props[p[1]].texture);
  if(hash==h::set_component){o.components[p[1]]={int(p[2]),int(p[3]),int(p[4])};++changes;return out(0);}
  if(hash==h::set_prop){check(a.size()==6&&p[4]==1&&p[5]==0,"prop ABI");o.props[p[1]]={int(p[2]),int(p[3])};++changes;return out(0);}
  if(hash==h::clear_prop){check(a.size()==3,"clear prop ABI");o.props[p[1]]={-1,0};++changes;return out(0);}
  if(hash==h::head_blend){check(a.size()==11&&p[0]==10&&p[1]==1&&p[2]==2&&p[3]==0&&p[4]==3&&p[5]==4&&p[6]==0&&p[7]==v_player::fc(.25f)&&p[8]==v_player::fc(.75f)&&p[9]==0&&p[10]==0,"heritage ABI");++heritage_calls;return out(0);}
  if(hash==h::makeup_count)return out(32);
  if(hash==h::overlay_tint){check(a.size()==5&&p[0]==10&&p[1]==4&&p[2]==2&&p[3]==12&&p[4]==14,"overlay tint ABI");++tint_calls;return out(0);}
  if(hash==h::tattoo_zone){check(a.size()==2&&p[0]==v_player::scenario_hash(v_player::tattoos[0].collection)&&p[1]==v_player::scenario_hash(v_player::tattoos[0].male),"tattoo zone ABI");return out(decoration_zone);}
  if(hash==h::tattoo_add){check(a.size()==3&&p[0]==10&&p[1]==v_player::scenario_hash(v_player::tattoos[0].collection)&&p[2]==v_player::scenario_hash(v_player::tattoos[0].male),"tattoo add ABI");++tattoos_added;return out(0);}
  if(hash==h::tattoo_clear){check(a.size()==1&&p[0]==10,"clear tattoo ABI");++tattoos_cleared;return out(0);}
  if(hash==h::get_eye)return out(eye);if(hash==h::set_eye){eye=int(p[1]);return out(0);}if(hash==h::hair_count)return out(64);if(hash==h::overlay_count)return out(5);if(hash==h::set_hair||hash==h::set_overlay||hash==h::set_face){++changes;return out(0);}
  if(hash==h::model_valid||hash==h::model_ped||hash==h::model_in_cd)return out(p[0]!=999);if(hash==h::dict_exists)return out(1);
  if(hash==h::request_model||hash==h::request_dict||hash==h::request_walk){++requests;if(hash==h::request_model)target=uint32_t(p[0]);return out(0);}
  if(hash==h::model_loaded||hash==h::dict_loaded||hash==h::walk_loaded)return out(loaded);
  if(hash==h::release_model||hash==h::release_dict||hash==h::release_walk){++releases;return out(0);}
  if(hash==h::set_model){check(p[0]==0&&p[1]==target,"model ABI");o.model=target;++changes;return out(0);}
  if(hash==h::ped_id)return out(10);if(hash==h::entity_model)return out(int(o.model));
  if(hash==h::play_clip){check(a.size()==11&&p[0]==10&&p[1]&&p[2],"clip ABI");clip_duration=std::bit_cast<int32_t>(uint32_t(p[5]));clip_flags=int(p[6]);clip_rate=std::bit_cast<float>(uint32_t(p[7]));++plays;return out(0);}
  if(hash==h::stop_clip){check(a.size()==4,"stop clip ABI");++stops;return out(0);}
  if(hash==h::set_walk||hash==h::reset_walk){++walks;return out(0);}
  return {};
 }
};
template<class Port> void test(){Mock<Port> n;GameSnapshot s;s.model=n.o.model;s.ped_low=10;s.health=100;s.player_valid=s.writes_enabled=true;v_player::sample(n,s,10,0);check(s.outfit_available&&s.model_change_available&&s.clip_available&&s.walk_available&&s.hair_tint_available&&s.face_feature_available&&s.eye_colour_available,"appearance caps");
 auto execute=[&](PlayerAction a){return v_player::execute(n,a,s,10,0,&s);};
 check(execute({ActionKind::CaptureOutfit})&&s.captured_outfit==n.o,"capture outfit");PlayerAction outfit{ActionKind::ApplyOutfit};outfit.outfit=s.captured_outfit;outfit.outfit.components[2]={3,1,2};outfit.outfit.components[11]={2,1,1};outfit.outfit.props[0]={-1,0};outfit.outfit.props[1]={2,1};outfit.outfit.include_hair=false;check(execute(outfit)&&n.o.components[2].drawable==0&&n.o.components[11].drawable==2&&n.o.props[0].drawable==-1&&n.o.props[1].drawable==2,"outfit application and preserve hair");
 auto writes=n.changes;outfit.outfit.components[3]={4,1,0};outfit.outfit.props[7]={6,0};check(!execute(outfit)&&n.changes==writes,"invalid prop preflight before clothing writes");outfit.outfit.model=123;check(!execute(outfit),"wrong model rejected");check(execute({ActionKind::SetEyeColour,false,6})&&n.eye==6,"eye readback");check(execute({ActionKind::SetHairTint,false,4,5})&&execute({ActionKind::SetFaceFeature,false,2,.5f})&&execute({ActionKind::SetHeadOverlay,false,2,3,.5f}),"grooming dispatch");check(!execute({ActionKind::SetFaceFeature,false,20,.5f})&&!execute({ActionKind::SetHeadOverlay,false,2,5,.5f}),"invalid face bounds");
 check(s.heritage_available&&s.overlay_tint_available&&s.makeup_tint_count==32&&s.tattoo_available&&s.tattoo_clear_available,"new appearance capabilities");
 PlayerAction heritage{ActionKind::SetHeritage};heritage.heritage={1,2,3,4,.25f,.75f};check(execute(heritage)&&n.heritage_calls==1,"heritage dispatch");heritage.heritage.skin_first=46;check(!execute(heritage)&&n.heritage_calls==1,"invalid heritage blocked");
 check(execute({ActionKind::SetOverlayTint,false,4,12,14})&&n.tint_calls==1,"makeup tint dispatch");check(!execute({ActionKind::SetOverlayTint,false,4,32,0})&&!execute({ActionKind::SetOverlayTint,false,0,1,1}),"invalid palette and slot blocked");
 check(execute({ActionKind::ApplyTattoo,false,0})&&n.tattoos_added==1,"tattoo dispatch");n.decoration_zone=6;check(!execute({ActionKind::ApplyTattoo,false,0})&&n.tattoos_added==1,"unmatched decoration zone rejected");check(!execute({ActionKind::ApplyTattoo,false,775}),"out of range tattoo blocked");
 check(execute({ActionKind::ClearTattoos})&&n.tattoos_cleared==1,"clear decorations dispatch");s.in_vehicle=true;check(!execute({ActionKind::ClearTattoos}),"clear in vehicle refused");s.in_vehicle=false;s.player_stream_busy=true;check(!execute({ActionKind::ClearTattoos}),"busy stream refuses decoration writes");s.player_stream_busy=false;
 PlayerAction set{ActionKind::ApplyTattooSet};set.tattoo_set.model=s.model;set.tattoo_set.count=1;set.tattoo_set.indices[0]=0;n.decoration_zone=v_player::tattoos[0].zone;check(execute(set)&&n.tattoos_added==2,"saved tattoo set dispatch");set.tattoo_set.count=2;set.tattoo_set.indices[1]=0;check(!execute(set)&&n.tattoos_added==2,"duplicate tattoo set refused");set.tattoo_set.count=1;n.decoration_zone=6;check(!execute(set)&&n.tattoos_added==2,"tattoo set preflight rejects wrong zone");
 s.model=0x9C9EFFD8u;check(!execute({ActionKind::ApplyTattoo,false,0}),"male-only tattoo refused for female model");s.model=n.o.model;
 v_player::StreamController c;PlayerAction model{ActionKind::ChangeModel};model.target_hash=123;check(c.request(model,s,0),"model queued");check(c.tick(n,s,0,true)==0&&n.requests==1,"model request nonblocking");check(c.tick(n,s,0,true)==0,"waiting");n.loaded=true;check(c.tick(n,s,0,true)==1&&n.o.model==123&&n.releases==1,"model confirmed");s.model=123;
 model.target_hash=999;check(c.request(model,s,0)&&c.tick(n,s,0,true)==-1&&n.requests==1,"invalid model rejected before request");model.target_hash=456;n.loaded=false;check(c.request(model,s,0)&&c.tick(n,s,0,true)==0&&c.request({ActionKind::CancelPlayerStream},s,0)&&c.tick(n,s,0,true)==-1&&n.releases==2,"cancel releases asset");
 int clip=-1,walk=-1;for(unsigned i=0;i<v_player::activities::activities.size();++i){auto k=v_player::activities::activities[i].kind;if(k==v_player::activities::ActivityKind::Clip&&clip<0)clip=i;if(k==v_player::activities::ActivityKind::Walk&&walk<0)walk=i;}
 check(clip>=0&&walk>=0,"catalogues exist");check(c.request({ActionKind::PlayClip,false,float(clip)},s,0)&&c.tick(n,s,0,true)==0,"clip streaming");n.loaded=true;check(c.tick(n,s,0,true)==2&&n.plays==1,"clip dispatched");check(n.clip_duration==v_player::activities::activities[clip].duration_ms&&n.clip_flags==v_player::activities::activities[clip].flags&&n.clip_rate==1,"default playback unchanged");check(c.request({ActionKind::StopClip},s,0)&&c.tick(n,s,0,true)==2&&n.stops==1,"targeted clip stop");PlayerAction custom{ActionKind::PlayClip,false,float(clip)};custom.playback={true,5000,.5f,false};check(c.request(custom,s,0)&&c.tick(n,s,0,true)==0&&c.tick(n,s,0,true)==2&&n.clip_duration==5000&&n.clip_rate==.5f&&(n.clip_flags&1)==0,"custom clip parameters");custom.playback.rate=2;check(!c.request(custom,s,0),"invalid playback rejected");check(c.request({ActionKind::ApplyWalkingStyle,false,float(walk)},s,0)&&c.tick(n,s,0,true)==0&&c.tick(n,s,0,true)==2&&n.walks==1,"walk dispatched");check(c.request({ActionKind::ResetWalkingStyle},s,0)&&c.tick(n,s,0,true)==2&&n.walks==2,"walk reset");check(c.request(model,s,0)&&c.tick(n,s,0,false)==-1,"nonstory cancellation");
 n.o.model=s.model=v_player::scenario_hash("player_zero");v_player::sample(n,s,10,0);check(s.story_cash_write&&s.story_cash_dollars==500,"story cash readback");PlayerAction cash{ActionKind::SetStoryCash};cash.amount=1234567;check(execute(cash)&&n.balance==cash.amount,"story cash write matched");cash.amount=-1;check(!execute(cash),"negative cash refused");s.model=123;check(!execute({ActionKind::SetStoryCash}),"non protagonist cash refused");
}
int main(){
    for(const auto& t:v_player::tattoos){check(!t.name.empty()&&!t.collection.empty()&&(!t.male.empty()||!t.female.empty())&&t.zone>=0&&t.zone<=5,"catalogue row valid");check(v_player::scenario_hash(t.collection)!=0,"collection hash nonzero");if(!t.male.empty())check(v_player::scenario_hash(t.male)!=0,"male overlay hash nonzero");if(!t.female.empty())check(v_player::scenario_hash(t.female)!=0,"female overlay hash nonzero");}
    auto file=std::filesystem::temp_directory_path()/"aurora-outfit-roundtrip-test.cfg";std::error_code ec;std::filesystem::remove(file,ec);
    v_player::OutfitCatalog saved,loaded;appearance::Outfit sample;sample.model=123;sample.props[0]={2,1};check(saved.put("Local","example",sample)&&v_player::save_outfits(file,saved)&&v_player::load_outfits(file,loaded),"outfit disk roundtrip");check(loaded.find("Local","example")&&loaded.find("Local","example")->value==sample,"outfit disk values");std::filesystem::remove(file,ec);
    v_player::TattooLibrary ts,tl;appearance::TattooSet draft;draft.model=0x705E61F2u;draft.count=1;draft.indices[0]=0;check(ts.put("Local","test tattoos",draft)&&v_player::save_tattoos(file,ts)&&v_player::load_tattoos(file,tl),"tattoo set round trip");check(tl.find("Local","test tattoos")&&tl.find("Local","test tattoos")->value==draft,"tattoo set values");std::filesystem::remove(file,ec);
    test<legacy::NativePort>();test<enhanced::NativePort>();for(auto hash:{h::head_blend,h::overlay_tint,h::makeup_count,h::tattoo_add,h::tattoo_zone,h::tattoo_clear,h::stat_get_int,h::stat_set_int,h::prop,h::prop_tex,h::prop_count,h::prop_tex_count,h::set_prop,h::clear_prop,h::model_in_cd,h::model_valid,h::model_ped,h::request_model,h::model_loaded,h::release_model,h::set_model,h::ped_id,h::entity_model,h::dict_exists,h::request_dict,h::dict_loaded,h::release_dict,h::play_clip,h::stop_clip,h::request_walk,h::walk_loaded,h::release_walk,h::set_walk,h::reset_walk,h::hair_count,h::set_hair,h::set_overlay,h::overlay_count,h::set_face,h::set_eye,h::get_eye}){bool l=false,e=false;for(auto a:legacy::native_lookup)if(a.original==hash)l=true;for(auto a:enhanced::native_lookup)if(a.original==hash)e=true;check(l&&e,"native available in both edition crossmaps");}std::cout<<"GTA V appearance and player streaming tests passed\n";}
