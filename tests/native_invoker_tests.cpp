#include "games/gta_v_enhanced/native_map.hpp"
#include "games/gta_v_enhanced/natives.hpp"
#include <bit>
#include <bitset>
#include <cstdlib>
#include <iostream>
#include <thread>
#include <unordered_set>
using namespace aurora::enhanced;
using aurora::native::Error;
void check(bool v,const char* msg){if(!v){std::cerr<<"FAIL: "<<msg<<'\n';std::exit(1);}}
constexpr size_t idx(NativeIndex i){return static_cast<size_t>(i);}
std::unordered_set<uint64_t> installed;
void install(NativeIndex i,NativeFn fn){const auto v=reinterpret_cast<uint64_t>(fn);installed.insert(v);NativeTable::data()[idx(i)]=v;}
template<class T> void put(ScriptCallContext* c,T v){std::memcpy(c->result,&v,sizeof(v));}
int calls=0,vector_mode=0;
uint64_t seen[8]{};uint32_t seen_count=0;
float as_f(uint64_t v){return std::bit_cast<float>(static_cast<uint32_t>(v));}
void record(ScriptCallContext* c){seen_count=c->arg_count;for(uint32_t i=0;i<c->arg_count&&i<8;++i)seen[i]=c->args[i];}
void h_player_id(ScriptCallContext* c){++calls;record(c);put<int32_t>(c,7);}
void h_health(ScriptCallContext* c){++calls;record(c);}
void h_coords(ScriptCallContext* c){++calls;record(c);const float v[3]{1.5f,-2.5f,3.5f};auto* r=static_cast<uint64_t*>(c->result);for(int i=0;i<3;++i){r[i]=0;std::memcpy(&r[i],&v[i],4);}}
void h_set_coords(ScriptCallContext* c){++calls;record(c);}
void h_ground(ScriptCallContext* c){++calls;record(c);*reinterpret_cast<float*>(c->args[3])=12.5f;put<int32_t>(c,1);}
void h_string(ScriptCallContext* c){++calls;record(c);put<int32_t>(c,c->args[0]?1:0);}
void h_phone(ScriptCallContext* c){
    ++calls;record(c);
    if(vector_mode==2){c->vector_targets[0]=reinterpret_cast<ScrVector*>(0x1000);}
    else if(vector_mode==3){c->vector_targets[0]=nullptr;}
    else c->vector_targets[0]=reinterpret_cast<ScrVector*>(c->args[0]);
    c->vector_sources[0][0]=1;c->vector_sources[0][1]=2;c->vector_sources[0][2]=3;
    c->vector_count=vector_mode==4?9:1;
}
void h_nested(ScriptCallContext* c){++calls;(void)natives::PLAYER::PLAYER_ID();put<int32_t>(c,static_cast<int32_t>(NativeInvoker::last_error()));}
void h_vector_leak(ScriptCallContext* c){++calls;c->vector_count=1;}
bool failing(NativeFn,ScriptCallContext*) noexcept{return false;}
void reset_table(){NativeTable::seed();calls=0;vector_mode=0;seen_count=0;NativeInvoker::reset_fault();}
template<class... A> void many(CallFrame& f,A... a){(f.push(a),...);}
int main(){

    static_assert(native_total==6720&&sizeof(ScriptCallContext)==0x80);
    check(crossmap.size()==native_total&&native_lookup.size()==native_total,"table sizes");
    std::unordered_set<uint64_t> translated(crossmap.begin(),crossmap.end());check(translated.size()==native_total,"translated hashes unique");
    std::bitset<native_total> indices;
    for(size_t i=0;i<native_total;++i){
        const auto& row=native_lookup[i];
        if(i)check(native_lookup[i-1].original<row.original,"lookup strictly ascending");
        check(row.index<native_total&&!indices.test(row.index),"lookup indices form a permutation");indices.set(row.index);
        check(lookup_position(row.original)==i&&native_index(row.original)==row.index,"lookup round trip");
    }
    check(!native_index(0)&&!native_index(~0ULL)&&lookup_position(0)==native_total,"unknown originals rejected");
    const auto pid=native_index(hash::player_id);
    check(pid&&*pid==idx(NativeIndex::PLAYER_ID)&&crossmap[*pid]==0x259BE71D8A81D4FAULL,"PLAYER_ID index and translation");
    for(const auto& m:native_mappings){const auto i=native_index(m.original);check(i&&crossmap[*i]==m.translated,"reference natives map to crossmap");}
    check(!native_index(0x1234)&&native_index(native_lookup[100].original),"any crossmap native resolves; unknown hashes do not");


    {CallFrame f;many(f,true,-1,1.25f,static_cast<const char*>("s"),nullptr,uint8_t{9});
     const auto* c=f.context();check(c->arg_count==6&&c->args[0]==1&&c->args[1]==0xFFFFFFFFULL&&c->args[4]==0&&c->args[5]==9,"scalar slots");
     check(as_f(c->args[2])==1.25f&&c->args[2]>>32==0,"float slot zero extended");check(f.valid(),"valid frame");}
    {CallFrame f;for(int i=0;i<40;++i)check(f.push(i),"fill 40 slots");check(!f.push(1)&&!f.valid(),"41st argument rejected");}
    {CallFrame f;ScrVector v[5];for(int i=0;i<4;++i)check(f.push(&v[i]),"four vector arguments");check(!f.push(&v[4])&&!f.valid(),"fifth vector refused");}


    reset_table();
    install(NativeIndex::PLAYER_ID,h_player_id);install(NativeIndex::SET_ENTITY_HEALTH,h_health);install(NativeIndex::GET_ENTITY_COORDS,h_coords);
    install(NativeIndex::SET_ENTITY_COORDS,h_set_coords);install(NativeIndex::GET_GROUND_Z_FOR_3D_COORD,h_ground);install(NativeIndex::IS_STRING_NULL,h_string);
    install(NativeIndex::GET_MOBILE_PHONE_POSITION,h_phone);install(NativeIndex::IS_PLAYER_PLAYING,h_nested);install(NativeIndex::PLAYER_PED_ID,h_vector_leak);
    const auto summary=NativeTable::classify([](uint64_t v){return installed.contains(v);});
    check(summary.total==native_total&&summary.usable+summary.rejected==native_total&&NativeTable::usable_count()==summary.usable,"classification totals");
    check(NativeTable::usable(idx(NativeIndex::PLAYER_ID))&&!NativeTable::usable(idx(NativeIndex::WAIT))&&!NativeTable::usable(native_total),"per-entry usability");
    {   // Dispatch is governed by crossmap lookup plus per-handler usability, not by a fixed list.
        bool outside=true;for(const auto& m:native_mappings)if(native_index(m.original)==idx(NativeIndex::IS_STRING_NULL))outside=false;
        check(outside&&NativeTable::usable(idx(NativeIndex::IS_STRING_NULL)),"an installed native outside the reference set is usable");
        // Installed above: PLAYER_ID, SET_ENTITY_HEALTH, GET_ENTITY_COORDS, IS_PLAYER_PLAYING and PLAYER_PED_ID are reference natives.
        check(reference_usable()==5,"reference_usable counts only reference natives with a usable handler");
    }
    check(natives::PLAYER::PLAYER_ID()==0&&calls==0&&NativeInvoker::last_error()==Error::disabled,"refused outside a call window");
    {
        NativeInvoker::Scope window;check(window.active(),"window opens");
        {NativeInvoker::Scope again;check(!again.active(),"windows do not nest");}
        check(natives::PLAYER::PLAYER_ID()==7&&calls==1&&seen_count==0&&NativeInvoker::last_error()==Error::ok,"zero-argument native");
        natives::ENTITY::SET_ENTITY_HEALTH(10,150,-1,0x1234);
        check(seen_count==4&&seen[0]==10&&seen[1]==150&&seen[2]==0xFFFFFFFFULL&&seen[3]==0x1234,"integer arguments");
        const auto pos=natives::ENTITY::GET_ENTITY_COORDS(10,1);
        check(pos.x==1.5f&&pos.y==-2.5f&&pos.z==3.5f&&seen[1]==1,"vector return from three result slots");
        natives::ENTITY::SET_ENTITY_COORDS(10,1.f,2.f,3.f,1,0,1,0);
        check(seen_count==8&&as_f(seen[1])==1.f&&as_f(seen[3])==3.f&&seen[3]>>32==0&&seen[6]==1,"float arguments");
        float z=0;check(natives::MISC::GET_GROUND_Z_FOR_3D_COORD(1.f,2.f,3.f,&z,0,0)==1&&z==12.5f,"pointer output argument");
        check(natives::MISC::IS_STRING_NULL("text")==1&&natives::MISC::IS_STRING_NULL(nullptr)==0,"string and null pointers");

        natives::Vector3 phone{9,9,9};
        natives::GTA::GET_MOBILE_PHONE_POSITION(&phone);
        check(NativeInvoker::last_error()==Error::ok&&phone.x==1&&phone.y==2&&phone.z==3,"vector write-back");
        for(int mode:{2,3,4}){vector_mode=mode;phone={9,9,9};natives::GTA::GET_MOBILE_PHONE_POSITION(&phone);
            check(phone.x==9&&phone.y==9&&phone.z==9&&NativeInvoker::last_error()==Error::backend_fault&&NativeInvoker::faulted(),"hostile vector target refused");NativeInvoker::reset_fault();}
        vector_mode=0;(void)natives::PLAYER::PLAYER_PED_ID();
        check(NativeInvoker::last_error()==Error::backend_fault&&NativeInvoker::faulted(),"unexpected vector reference faults a non-vector native");NativeInvoker::reset_fault();

        check(natives::PLAYER::IS_PLAYER_PLAYING(0)==static_cast<int>(Error::reentrant),"native invoked from a native is refused");
        const auto before=calls;natives::BUILTIN::WAIT(1);check(calls==before&&NativeInvoker::last_error()==Error::unknown_hash,"unresolved handler not dispatched");
        uint64_t result[10]{};const std::array<uint64_t,1> arg{5};
        check(NativeInvoker::call_cells(idx(NativeIndex::PLAYER_ID),arg,result)==Error::ok&&result[0]==7&&seen_count==1&&seen[0]==5,"raw cells");
        {const std::array<uint64_t,1> one{1};check(NativeInvoker::call_cells(idx(NativeIndex::IS_STRING_NULL),one,result)==Error::ok&&result[0]==1,"raw cells reach a native outside the reference set");}
        check(NativeInvoker::call_cells(idx(NativeIndex::PLAYER_PED_ID),{},result)==Error::backend_fault&&NativeInvoker::faulted(),"raw path refuses vector references");NativeInvoker::reset_fault();
        check(NativeInvoker::call_cells(native_total,{},result)==Error::unknown_hash,"index bound");

        NativeInvoker::set_dispatch(failing);
        check(natives::PLAYER::PLAYER_ID()==0&&NativeInvoker::last_error()==Error::backend_fault&&NativeInvoker::faulted(),"dispatch fault");
        NativeInvoker::set_dispatch(nullptr);NativeInvoker::reset_fault();

        Error other=Error::ok;int after=calls;std::thread t([&]{(void)natives::PLAYER::PLAYER_ID();other=NativeInvoker::last_error();});t.join();
        check(other==Error::wrong_thread&&calls==after,"thread gate");
    }
    check(natives::PLAYER::PLAYER_ID()==0&&NativeInvoker::last_error()==Error::disabled,"window closes");
    {Error from=Error::ok;{NativeInvoker::Scope window;std::thread t([&]{NativeInvoker::Scope refused;from=refused.active()?Error::ok:Error::disabled;});t.join();}
     check(from==Error::disabled,"second thread cannot open an active window");}


    reset_table();auto* e=NativeTable::data();e[0]=e[1]=e[2]=0x10;e[3]=0x20;e[4]=0;
    for(size_t i=5;i<native_total;++i)e[i]=0x10000;
    const auto s=NativeTable::classify([](uint64_t v){return v!=0&&v<0x1000;});
    check(s.usable==4&&s.shared==2&&s.rejected==native_total-4&&NativeTable::usable(3)&&!NativeTable::usable(4),"shared handler accounting");
    NativeTable::seed();check(NativeTable::entry(idx(NativeIndex::PLAYER_ID))==0x259BE71D8A81D4FAULL&&NativeTable::usable_count()==0,"seed restores translated hashes");
    std::cout<<"Enhanced invoker tests passed: crossmap integrity, lookup, frame packing, typed wrappers, vector write-back, call window, thread and reentrancy gates, fault handling, raw cells\n";
}
