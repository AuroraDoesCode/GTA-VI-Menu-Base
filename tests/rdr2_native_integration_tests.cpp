#include "games/rdr2/backend.hpp"
#include "games/rdr2/entry.hpp"
#include "games/rdr2/typed_natives/natives.hpp"
#include <cstdlib>
#include <iostream>
#include <thread>
using namespace aurora;
using namespace aurora::rdr2::typed;
namespace {
void check(bool ok,const char* why){if(!ok){std::cerr<<why<<'\n';std::exit(1);}}
rdr2::Session story=rdr2::Session::Story;
int ped=10,mount=20,health=40,mount_health=30,hour=7,minute=12,writes=0,network=0;
bool omit_clock=false,omit_required=false,omit_visibility=false;
bool logged_count=false;
void log(const char* message) noexcept { if (std::strstr(message,"RDR2 native table:") && std::strstr(message,"7130 definitions")) logged_count=true; }
int horse_cores[2]={25,30},cores[3]={40,55,70},base_ranks[3]={2,3,4},cash_balance=12345;
int visible=1,ragdoll=1,invincible=0,paused=0,cleaned=0;
float heading_value=90.f,scale=1.f,player_stamina=.4f,mount_stamina=.5f;
int arg(CallContext* c,unsigned i){return static_cast<int>(c->args[i]);}
template<class T> void ret(CallContext* c,T v){std::memcpy(c->result,&v,sizeof(v));}
void zero(CallContext* c){ret(c,0);}
void online(CallContext* c){ret(c,network);}
void cash_get(CallContext* c){ret(c,cash_balance);}
void cash_add(CallContext* c){check(arg(c,0)>0&&std::uint32_t(arg(c,1))==0x2CD419DCu,"cash add ABI");cash_balance+=arg(c,0);ret(c,1);}
void cash_remove(CallContext* c){check(arg(c,0)>0,"cash remove ABI");cash_balance-=arg(c,0);ret(c,1);}
void rank_base(CallContext* c){ret(c,base_ranks[arg(c,1)]);}
void rank_max(CallContext* c){ret(c,8);}
void rank_set(CallContext* c){base_ranks[arg(c,1)]=arg(c,2);}
void rank_get(CallContext* c){ret(c,3+arg(c,1));}
void core_get(CallContext* c){ret(c,arg(c,0)==ped?cores[arg(c,1)]:horse_cores[arg(c,1)]);}
void core_set(CallContext* c){if(arg(c,0)==ped)cores[arg(c,1)]=arg(c,2);else horse_cores[arg(c,1)]=arg(c,2);}
void get_ped(CallContext* c){ret(c,ped);}
void exists(CallContext* c){ret(c,int(arg(c,0)==ped||arg(c,0)==mount));}
void get_health(CallContext* c){ret(c,arg(c,0)==ped?health:mount_health);}
void max_health(CallContext* c){ret(c,arg(c,0)==ped?100:80);}
ScrVector pos{10.f,20.f,30.f};
void coords(CallContext* c){ret(c,pos);}
void heading(CallContext* c){ret(c,heading_value);}
float float_arg(CallContext* c,unsigned i){float v;std::memcpy(&v,&c->args[i],sizeof(v));return v;}
int wagon=0,ammo=15,teleports=0,ammo_writes=0;std::uint32_t weapon=0x12345678;
void on_foot(CallContext* c){ret(c,int(!mount&&!wagon));}
void in_vehicle(CallContext* c){ret(c,wagon);}
void teleport(CallContext* c){check(arg(c,0)==ped&&arg(c,4)==0&&arg(c,5)==0&&arg(c,6)==1,"teleport ABI");pos={float_arg(c,1),float_arg(c,2),float_arg(c,3)};++teleports;}
void weapon_get(CallContext* c){check(arg(c,0)==ped&&arg(c,2)==0&&arg(c,3)==0&&arg(c,4)==0,"weapon read ABI");*reinterpret_cast<std::uint32_t*>(c->args[1])=weapon;ret(c,int(weapon!=0));}
void weapon_valid(CallContext* c){ret(c,int(std::uint32_t(arg(c,0))==weapon));}
void ammo_get(CallContext* c){check(std::uint32_t(arg(c,1))==weapon,"weapon ammo target");ret(c,ammo);}
void ammo_max(CallContext* c){check(std::uint32_t(arg(c,2))==weapon,"weapon maximum ABI");*reinterpret_cast<int*>(c->args[1])=100;ret(c,1);}
void ammo_set(CallContext* c){check(std::uint32_t(arg(c,1))==weapon,"ammo write target");ammo=arg(c,2);++ammo_writes;}
void stamina_get(CallContext* c){ret(c,arg(c,0)==ped?player_stamina:mount_stamina);}
void stamina_max(CallContext* c){ret(c,100.f);}
void stamina_restore(CallContext* c){check(arg(c,0)==0&&float_arg(c,1)==1.f,"player stamina ABI");player_stamina=1.f;}
void mount_stamina_restore(CallContext* c){check(arg(c,0)==mount&&float_arg(c,1)==100.f,"mount stamina ABI");mount_stamina=1.f;}
void set_heading(CallContext* c){heading_value=float_arg(c,1);}
void get_visible(CallContext* c){ret(c,visible);}
void set_visible(CallContext* c){visible=arg(c,1);}
void get_ragdoll(CallContext* c){ret(c,ragdoll);}
void set_ragdoll(CallContext* c){ragdoll=arg(c,1);}
void player_id(CallContext* c){ret(c,0);}
void player_ped(CallContext* c){ret(c,ped);}
void get_god(CallContext* c){ret(c,invincible);}
void set_god(CallContext* c){invincible=arg(c,1);}
void clean(CallContext*){++cleaned;}
void pause_clock(CallContext* c){paused=arg(c,0);}
void set_scale(CallContext* c){scale=float_arg(c,0);}
std::uint32_t model_hash=123,outfit_hash=0xFA; int outfit_calls=0,scale_calls=0;float body_scale=1.f;
void model(CallContext* c){ret(c,model_hash);}
void outfit_count(CallContext* c){check(arg(c,0)==ped,"outfit count target");ret(c,4);}
void outfit_get(CallContext* c){ret(c,outfit_hash);}
void outfit_set(CallContext* c){check(arg(c,0)==ped&&arg(c,1)>=0&&arg(c,1)<4&&arg(c,2)==0,"outfit preset ABI");++outfit_calls;outfit_hash=0xFA+arg(c,1);}
void character_scale(CallContext* c){check(arg(c,0)==ped,"scale target");++scale_calls;body_scale=float_arg(c,1);}
void frame(CallContext* c){ret(c,42);}
void timer(CallContext* c){ret(c,1234);}
void mounted(CallContext* c){ret(c,mount!=0?1:0);}
void get_mount(CallContext* c){ret(c,mount);}
void set_health(CallContext* c){++writes;if(arg(c,0)==ped)health=arg(c,1);else mount_health=arg(c,1);}
void get_hour(CallContext* c){ret(c,hour);}
void get_minute(CallContext* c){ret(c,minute);}
void set_clock(CallContext* c){++writes;hour=arg(c,0);minute=arg(c,1);}
void fix(CallContext*){}
rdr2::Session probe() noexcept{return story;}
NativeHandler resolve(std::int64_t hash){
    const auto h=static_cast<std::uint64_t>(hash);
    if(h==last_registered_probe)return &zero;
    const auto i=native_index(h);if(!i)return nullptr;
    switch(static_cast<NativeIndex>(*i)){
    case NativeIndex::NETWORK_IS_GAME_IN_PROGRESS:case NativeIndex::NETWORK_IS_SESSION_ACTIVE:case NativeIndex::NETWORK_IS_IN_SESSION:return &online;
    case NativeIndex::GET_NUM_META_PED_OUTFITS:return &outfit_count;
    case NativeIndex::_GET_PED_META_OUTFIT_HASH:return &outfit_get;
    case NativeIndex::_EQUIP_META_PED_OUTFIT_PRESET:return &outfit_set;
    case NativeIndex::_SET_PED_SCALE:return &character_scale;
    case NativeIndex::PLAYER_PED_ID:return &get_ped;
    case NativeIndex::DOES_ENTITY_EXIST:return &exists;
    case NativeIndex::GET_ENTITY_HEALTH:return &get_health;
    case NativeIndex::_GET_PED_STAMINA_NORMALIZED:return &stamina_get;
    case NativeIndex::_GET_PED_MAX_STAMINA:return &stamina_max;
    case NativeIndex::RESTORE_PLAYER_STAMINA:return &stamina_restore;
    case NativeIndex::_RESTORE_PED_STAMINA:return &mount_stamina_restore;
    case NativeIndex::_GET_ATTRIBUTE_CORE_VALUE:return &core_get;
    case NativeIndex::GET_ATTRIBUTE_RANK:return &rank_get;
    case NativeIndex::_MONEY_GET_CASH_BALANCE:return &cash_get;
    case NativeIndex::_MONEY_INCREMENT_CASH_BALANCE:return &cash_add;
    case NativeIndex::_MONEY_DECREMENT_CASH_BALANCE:return &cash_remove;
    case NativeIndex::GET_ATTRIBUTE_BASE_RANK:return &rank_base;
    case NativeIndex::GET_MAX_ATTRIBUTE_RANK:return &rank_max;
    case NativeIndex::SET_ATTRIBUTE_BASE_RANK:return &rank_set;
    case NativeIndex::_SET_ATTRIBUTE_CORE_VALUE:return &core_set;
    case NativeIndex::GET_ENTITY_MAX_HEALTH:return &max_health;
    case NativeIndex::GET_ENTITY_COORDS:return omit_required?nullptr:&coords;
    case NativeIndex::IS_PED_ON_FOOT:return &on_foot;
    case NativeIndex::IS_PED_IN_ANY_VEHICLE:return &in_vehicle;
    case NativeIndex::SET_ENTITY_COORDS_NO_OFFSET:return &teleport;
    case NativeIndex::GET_CURRENT_PED_WEAPON:return &weapon_get;
    case NativeIndex::IS_WEAPON_VALID:return &weapon_valid;
    case NativeIndex::GET_AMMO_IN_PED_WEAPON:return &ammo_get;
    case NativeIndex::GET_MAX_AMMO:return &ammo_max;
    case NativeIndex::SET_PED_AMMO:return &ammo_set;
    case NativeIndex::GET_ENTITY_HEADING:return &heading;
    case NativeIndex::SET_ENTITY_HEADING:return &set_heading;
    case NativeIndex::IS_ENTITY_VISIBLE:return &get_visible;
    case NativeIndex::SET_ENTITY_VISIBLE:return omit_visibility?nullptr:&set_visible;
    case NativeIndex::CAN_PED_RAGDOLL:return &get_ragdoll;
    case NativeIndex::SET_PED_CAN_RAGDOLL:return &set_ragdoll;
    case NativeIndex::PLAYER_ID:return &player_id;
    case NativeIndex::GET_PLAYER_PED:return &player_ped;
    case NativeIndex::GET_PLAYER_INVINCIBLE:return &get_god;
    case NativeIndex::SET_PLAYER_INVINCIBLE:return &set_god;
    case NativeIndex::CLEAR_PED_BLOOD_DAMAGE:return &clean;
    case NativeIndex::PAUSE_CLOCK:return &pause_clock;
    case NativeIndex::SET_TIME_SCALE:return &set_scale;
    case NativeIndex::GET_ENTITY_MODEL:return &model;
    case NativeIndex::GET_FRAME_COUNT:return &frame;
    case NativeIndex::GET_GAME_TIMER:return &timer;
    case NativeIndex::IS_PED_ON_MOUNT:return &mounted;
    case NativeIndex::GET_MOUNT:return &get_mount;
    case NativeIndex::SET_ENTITY_HEALTH:return &set_health;
    case NativeIndex::GET_CLOCK_HOURS:return &get_hour;
    case NativeIndex::GET_CLOCK_MINUTES:return &get_minute;
    case NativeIndex::SET_CLOCK_TIME:return omit_clock?nullptr:&set_clock;
    default:return nullptr;
    }
}
}
int main(){
    const Resolver resolver{&resolve,&fix};
    initialise_rdr2_game_bridge("preview",nullptr);
    check(!bind_rdr2_native_provider(resolver,&probe),"preview refuses provider");
    stop_rdr2_game_bridge();
    initialise_rdr2_game_bridge("composition-ui",&log);
    omit_required=true;check(!bind_rdr2_native_provider(resolver,&probe),"missing required handler");omit_required=false;
    story=rdr2::Session::Unknown;check(!bind_rdr2_native_provider(resolver,&probe),"unknown session refuses bind");story=rdr2::Session::Story;
    check(bind_rdr2_native_provider(resolver,&probe),"bind succeeds");
    check(logged_count,"native table summary logged");
    check(!bind_rdr2_native_provider(resolver,&probe),"duplicate bind rejected");
    auto& b=rdr2_backend();
    std::thread wrong([]{tick_rdr2_native_provider();});wrong.join();check(!b.view().fresh,"wrong thread cannot tick");
    tick_rdr2_native_provider();auto v=b.view();
    check(v.fresh&&v.sample.player&&v.sample.player->id==10&&v.sample.player->vitals.health==40,"player telemetry");
    check(v.sample.player->z==30.f&&v.sample.player->mount&&v.sample.player->mount->id==20,"vector and mount telemetry");
    check(v.capabilities.restore_health&&v.capabilities.restore_mount_health&&v.capabilities.set_clock&&!v.capabilities.restore_dead_eye,"capabilities");
    check(v.capabilities.restore_stamina&&v.capabilities.restore_mount_stamina&&v.sample.player->vitals.stamina==40.f&&v.sample.player->mount->vitals.stamina==50.f,"stamina readback");
    check(b.request_player_action({ActionKind::RestoreStamina}),"player stamina queue");tick_rdr2_native_provider();check(player_stamina==1.f&&b.view().result==rdr2::Result::Confirmed,"player stamina restore");
    check(b.request({rdr2::Operation::RestoreMountStamina}),"mount stamina queue");tick_rdr2_native_provider();check(mount_stamina==1.f&&b.view().result==rdr2::Result::Confirmed,"mount stamina restore");
    check(b.request({rdr2::Operation::RestoreHealth}),"heal queue");tick_rdr2_native_provider();check(health==100&&b.view().result==rdr2::Result::Confirmed,"heal readback");
    check(b.request({rdr2::Operation::RestoreMountHealth}),"mount queue");tick_rdr2_native_provider();check(mount_health==80&&b.view().result==rdr2::Result::Confirmed,"mount heal readback");
    check(b.request({rdr2::Operation::SetClock,{12,30}}),"clock queue");tick_rdr2_native_provider();check(hour==12&&minute==30&&b.view().result==rdr2::Result::Confirmed,"clock readback");
    check(b.request({rdr2::Operation::RestoreHealth}),"queue before session change");network=1;tick_rdr2_native_provider();check(writes==3&&!b.view().sample.player&&b.view().result==rdr2::Result::Cancelled,"network state cancels without write");network=0;
    tick_rdr2_native_provider();check(b.request({rdr2::Operation::RestoreMountHealth}),"mount queue before target change");mount=21;tick_rdr2_native_provider();check(writes==3&&b.view().result==rdr2::Result::Cancelled,"target change cancels");
    check(b.snapshot().native_count==NativeTable::usable_count() && b.snapshot().native_count>0 && b.view().natives.defined==native_total,"native count copied to shared snapshot");
    check(b.snapshot().frame==42 && b.snapshot().timer_ms==1234 && b.snapshot().model==123,"extra telemetry");
    auto action=[&](PlayerAction a,rdr2::Result expected){check(b.request_player_action(a),"shared request queues");tick_rdr2_native_provider();check(b.view().result==expected,"action status");};
    check(!b.request_player_action({ActionKind::HealthPercent,false,101}),"invalid health target rejected");
    check(!b.request_player_action({ActionKind::TimeScale,false,0}),"invalid time scale rejected");
    action({ActionKind::HealthPercent,false,75},rdr2::Result::Confirmed);check(health==75,"percentage health");
    action({ActionKind::Heading,false,180},rdr2::Result::Confirmed);check(heading_value==180,"heading set");
    action({ActionKind::Visible,false},rdr2::Result::Confirmed);check(!visible,"visibility disabled");
    action({ActionKind::Visible,true},rdr2::Result::Confirmed);check(visible,"visibility restored");
    action({ActionKind::Ragdoll,false},rdr2::Result::Confirmed);check(!ragdoll,"ragdoll disabled");
    action({ActionKind::God,true},rdr2::Result::Confirmed);check(invincible,"god enabled");
    action({ActionKind::God,false},rdr2::Result::Confirmed);check(!invincible,"god disabled");
    action({ActionKind::CleanPlayer},rdr2::Result::Returned);check(cleaned==1,"clean call");
    action({ActionKind::PauseClock,true},rdr2::Result::Returned);check(paused,"clock paused");
    action({ActionKind::PauseClock,false},rdr2::Result::Returned);check(!paused,"clock resumed");
    action({ActionKind::TimeScale,false,.5f},rdr2::Result::Returned);check(scale==.5f,"time scale");
    action({ActionKind::TimeScale,false,1.f},rdr2::Result::Returned);check(scale==1.f,"normal time scale");
    check(b.snapshot().attribute_ranks[2]==5&&b.snapshot().story_cash_cents==12345,"rank and cash readback");
    PlayerAction cash{ActionKind::SetStoryCash};cash.amount=20000;action(cash,rdr2::Result::Confirmed);check(cash_balance==20000,"cash increment");cash.amount=5000;action(cash,rdr2::Result::Confirmed);check(cash_balance==5000,"cash decrement");cash.amount=-1;check(!b.request_player_action(cash),"negative cash refused");
    PlayerAction rank{ActionKind::SetAttributeRank,false,1.f};rank.amount=7;action(rank,rdr2::Result::Confirmed);check(base_ranks[1]==7,"attribute base rank readback");rank.amount=9;check(!b.request_player_action(rank),"rank cap enforced");
    check(b.snapshot().attribute_cores[1]==55&&b.view().capabilities.cores,"core telemetry and capability");
    action({ActionKind::RestoreHealthCore},rdr2::Result::Confirmed);check(cores[0]==100,"health core");
    action({ActionKind::RestoreStaminaCore},rdr2::Result::Confirmed);check(cores[1]==100,"stamina core");
    action({ActionKind::RestoreDeadEyeCore},rdr2::Result::Confirmed);check(cores[2]==100,"dead eye core");
    tick_rdr2_native_provider();check(b.view().capabilities.mount_cores&&b.view().sample.player->mount->vitals.cores[0]==25,"horse core sample");
    check(b.request({rdr2::Operation::RestoreMountHealthCore}),"horse core request");tick_rdr2_native_provider();check(horse_cores[0]==100&&b.view().result==rdr2::Result::Confirmed,"horse core restore");
    check(b.request({rdr2::Operation::RestoreMountStaminaCore}),"horse stamina core request");mount=22;tick_rdr2_native_provider();check(horse_cores[1]==30&&b.view().result==rdr2::Result::Cancelled,"changed mount cancels core restore");
    PlayerAction tp{ActionKind::Teleport,false,100,200,300};check(!b.request_player_action(tp),"mounted teleport refused");mount=0;wagon=1;tick_rdr2_native_provider();check(!b.request_player_action(tp),"wagon teleport refused");wagon=0;tick_rdr2_native_provider();
    check(!b.request_player_action({ActionKind::Teleport,false,30000,0,0}),"out of bounds coordinates rejected");
    check(b.view().sample.player->outfit_count==4&&b.view().capabilities.outfit_presets,"outfit count and capability");PlayerAction outfit{ActionKind::RdrOutfitPreset};outfit.target_hash=model_hash;outfit.amount=2;action(outfit,rdr2::Result::Returned);check(outfit_calls==1&&outfit_hash==0xFC,"outfit preset dispatch");outfit.amount=4;check(!b.request_player_action(outfit),"invalid outfit index");outfit.amount=1;check(b.request_player_action(outfit),"queue outfit");model_hash=456;tick_rdr2_native_provider();check(b.view().result==rdr2::Result::Cancelled&&outfit_calls==1,"changed model cancels outfit");model_hash=123;tick_rdr2_native_provider();
    PlayerAction morph{ActionKind::RdrCharacterScale,false,1.2f};morph.target_hash=model_hash;action(morph,rdr2::Result::Returned);check(scale_calls==1&&body_scale==1.2f,"body scale dispatch");morph.x=2.f;check(!b.request_player_action(morph),"invalid scale");morph.x=1.f;action(morph,rdr2::Result::Returned);check(body_scale==1.f,"reset scale");
    action(tp,rdr2::Result::Confirmed);check(teleports==1&&pos.x==100&&pos.y==200&&pos.z==300,"teleport coordinates readback");
    check(b.snapshot().current_weapon==weapon&&b.snapshot().current_ammo_write,"weapon telemetry");
    PlayerAction ammunition{ActionKind::SetCurrentAmmo,false,50};ammunition.target_hash=weapon;action(ammunition,rdr2::Result::Confirmed);check(ammo==50,"ammo confirmed");
    ammunition.x=101;check(!b.request_player_action(ammunition),"ammo capacity enforced");ammunition.x=25;check(b.request_player_action(ammunition),"ammo queues");weapon++;tick_rdr2_native_provider();check(ammo_writes==1&&b.view().result==rdr2::Result::Cancelled,"weapon change cancels ammo");
    stop_rdr2_game_bridge();check(!NativeTable::bound()&&!b.view().attached&&!b.snapshot().native_count,"shutdown unbinds and clears count");
    initialise_rdr2_game_bridge("composition-ui",nullptr);omit_clock=true;omit_visibility=true;check(bind_rdr2_native_provider(resolver,&probe),"partial optional capabilities accepted");tick_rdr2_native_provider();check(!b.view().capabilities.set_clock&&!b.request({rdr2::Operation::SetClock,{10,0}}),"missing clock writer disabled");check(!b.view().capabilities.visibility&&!b.request_player_action({ActionKind::Visible,false}),"missing visibility writer disabled");stop_rdr2_game_bridge();
    std::cout<<"RDR2 native adapter lifecycle, telemetry, readback and isolation passed\n";
}
