#pragma once
#include "vehicle_actions.hpp"
namespace aurora::native::ped_spawn {
inline constexpr std::uint64_t task_type=0x50C400F33D4A0D55ULL;
inline constexpr std::array required{
    Anchor{"IS_MODEL_A_PED",0x292E82253C0F6216ULL,0},
    Anchor{"VI_CREATE_PED_ASYNC",0x84FAC91ED5FE7B56ULL,0},
    Anchor{"IS_ENTITY_A_PED",0xD225B15A307E896EULL,0}};
inline std::array<std::uint64_t,14> cells(std::uint64_t model, Vec3 pos,float heading,std::uint32_t token) noexcept {
    std::array<std::uint64_t,14> a{model,0,0,0,1,0,1,0,0,static_cast<std::uint32_t>(-15793149),1,0,0,token};
    std::memcpy(a.data()+1,&pos,16); std::memcpy(a.data()+3,&heading,4); return a;
}
inline Result<std::uint64_t> create(Invoker& inv,std::uint64_t model,Vec3 pos,float heading,std::uint32_t token) noexcept {
    if(!model||!token||!valid_coords(pos)||!std::isfinite(heading))return {};
    const auto a=cells(model,pos,heading,token);
    return inv.invoke<std::uint64_t>(required[1].hash,a[0],a[1],a[2],a[3],a[4],a[5],a[6],a[7],a[8],a[9],a[10],a[11],a[12],a[13]);
}
inline bool nearby(Vec3 origin,Vec3 forward,Vec3& out) noexcept {
    if(!spawn_position(origin,forward,out))return false;
    out={origin.x+(out.x-origin.x)*.5f,origin.y+(out.y-origin.y)*.5f,origin.z+.25f,0};return valid_coords(out);
}
inline bool verify(Invoker& inv,Guid entity,std::uint64_t model) noexcept {
    if(!valid_ped(entity)||!model)return false;
    const auto exists=inv.invoke<bool>(vh(VExists),entity);
    if(!exists||!exists.value)return false;
    const auto type=inv.invoke<bool>(required[2].hash,entity);
    if(!type||!type.value)return false;
    const auto actual=inv.invoke<std::uint64_t>(anchors[7].hash,entity);
    return actual&&actual.value==model;
}
inline bool show(Invoker& inv,Guid entity) noexcept {
    if(!inv.invoke<void>(player_anchors[3].hash,entity,true))return false;
    const auto visible=inv.invoke<bool>(player_anchors[4].hash,entity);return visible&&visible.value;
}

struct Record {Guid entity{};std::uint64_t model{};};
struct Registry {
    std::array<Record,32> records{};unsigned count=0;

    template<class Probe> unsigned prune(Probe probe) noexcept {
        unsigned keep=0;
        for(unsigned i=0;i<count;++i)if(probe(records[i])!=0)records[keep++]=records[i];
        const unsigned removed=count-keep;for(unsigned i=keep;i<count;++i)records[i]={};count=keep;return removed;
    }
    bool add(Guid entity,std::uint64_t model) noexcept {
        if(!valid_ped(entity)||!model)return false;
        for(unsigned i=0;i<count;++i)if(native::same(records[i].entity,entity))return false;
        if(count==records.size())return false;
        records[count++]={entity,model};return true;
    }
};
}
