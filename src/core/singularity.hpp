#pragma once
#include "core/black_hole.hpp"
#include <type_traits>
#include <cstddef>
namespace aurora::black_hole {
using Time = std::chrono::steady_clock::time_point;
template<class Id> constexpr bool same_id(Id a,Id b) noexcept {
    if constexpr(std::is_integral_v<Id>) return a==b;
    else return a.low==b.low&&a.high==b.high;
}



template<class Id,size_t N=512> class VehicleProtection {
    std::array<Id,N> ids_{};
    size_t count_=0;
    bool saturated_=false;
public:
    bool protected_id(Id id) const noexcept {
        if(saturated_)return true;
        for(size_t j=0;j<count_;++j)if(same_id(ids_[j],id))return true;
        return false;
    }
    void remember(Id id) noexcept {
        if(same_id(id,Id{})||protected_id(id))return;
        if(count_==N){saturated_=true;return;}
        ids_[count_++]=id;
    }
};
template<class Id> struct Candidate {
    Id id{};
    EntityKind kind=EntityKind::Ped;
    std::uint64_t model=0;
    float distance=0;
};


template<class Id,size_t N> class FairSelection {
    std::array<std::array<Candidate<Id>,N>,3> buckets_{};
    std::array<size_t,3> sizes_{};
    unsigned eligible_=0;size_t next_kind_=0;
public:
    void reset() noexcept {sizes_={};eligible_=0;}
    void add(Candidate<Id> v) noexcept {
        if(!std::isfinite(v.distance)||v.distance<0||same_id(v.id,Id{}))return;
        const auto k=static_cast<unsigned>(v.kind);
        if(k>=buckets_.size())return;
        for(size_t i=0;i<sizes_[k];++i)if(same_id(buckets_[k][i].id,v.id))return;
        ++eligible_;
        auto& b=buckets_[k];auto& n=sizes_[k];
        if(n<N)b[n++]=v;
        else {auto far=std::max_element(b.begin(),b.end(),[](const auto& a,const auto& c){return a.distance<c.distance;});if(v.distance<far->distance)*far=v;}
    }
    size_t select(std::array<Candidate<Id>,N>& out,Status& status,size_t budget=N) noexcept {
        budget=std::min(budget,N);status.selected={};
        for(size_t k=0;k<3;++k)std::sort(buckets_[k].begin(),buckets_[k].begin()+sizes_[k],[](const auto& a,const auto& b){return a.distance<b.distance;});
        std::array<size_t,3> next{};size_t count=0;
        while(count<budget){
            bool any=false;
            for(size_t shift=0;shift<3&&count<budget;++shift){
                const size_t k=(next_kind_+shift)%3;if(next[k]>=sizes_[k])continue;
                auto v=buckets_[k][next[k]++];any=true;
                bool duplicate=false;for(size_t i=0;i<count;++i)if(same_id(out[i].id,v.id))duplicate=true;
                if(!duplicate){out[count++]=v;++status.selected[k];}
            }
            if(!any)break;
        }
        if(count)next_kind_=(next_kind_+1)%3;
        status.budget_limited=eligible_>count?eligible_-static_cast<unsigned>(count):0;
        return count;
    }
};


template<class Id,size_t N=128> class TornadoCooldown {
    struct Entry {Id id{};Time until{};};
    std::array<Entry,N> entries_{};
public:
    void reset() noexcept {entries_={};}
    bool cooling(Id id,Time now) const noexcept {
        for(const auto& e:entries_)if(e.until>now&&same_id(e.id,id))return true;
        return false;
    }
    void add(Id id,Time now,std::chrono::milliseconds duration=std::chrono::seconds(4)) noexcept {
        for(auto& e:entries_)if(e.until<=now||same_id(e.id,id)){e={id,now+duration};return;}
        auto slot=std::min_element(entries_.begin(),entries_.end(),[](const auto& a,const auto& b){return a.until<b.until;});
        *slot={id,now+duration};
    }
};
template<class Id,size_t N> class CapturePool {
    struct Slot {Candidate<Id> target{};Vec3 anchor{};Time since{};bool occupied=false,crushed=false,inside=false;};
    std::array<Slot,N> slots_{};
    struct Retry { Id id{};Time due{}; };
    std::array<Retry,N*2> retired_{};size_t retire_next_=0;
    Time last_{};
    void retry_later(Id id,Time now) noexcept {retired_[retire_next_++%retired_.size()]={id,now+std::chrono::seconds(3)};}
public:
    void reset() noexcept {slots_={};retired_={};retire_next_=0;last_={};}

    bool refresh(Time now) noexcept {
        const bool gap=last_!=Time{}&&(now<last_||now-last_>std::chrono::milliseconds(500));
        if(gap)reset();
        last_=now;return gap;
    }
    bool contains(Id id) const noexcept {for(const auto& s:slots_)if(s.occupied&&same_id(s.target.id,id))return true;return false;}
    bool retired(Id id) const noexcept {for(const auto& t:retired_)if(same_id(t.id,id)&&last_<t.due)return true;return false;}
    size_t size() const noexcept {size_t n=0;for(const auto& s:slots_)if(s.occupied)++n;return n;}
    bool admit(Candidate<Id> t,Vec3 center,Settings s,Time now) noexcept {
        if(!t.model||contains(t.id)||retired(t.id))return false;
        for(size_t j=0;j<N;++j)if(!slots_[j].occupied){

            const float a=float(j)*2.39996323f,r=s.core*.13f*std::sqrt(float(j)/float(N));
            slots_[j]={t,center+Vec3{std::cos(a)*r,std::sin(a)*r,0},now,true,false,true};return true;
        }
        return false;
    }
    template<class Eligible,class Position,class Steer,class Crush,class Erase>
    bool tick(Settings s,Vec3 center,Time now,Status& status,Eligible eligible,Position position,Steer steer,Crush crush,Erase erase) noexcept {
        status.crushing=status.held=0;status.compression=0.f;
        for(auto& e:slots_)if(e.occupied){
            auto t=e.target;
            if(!eligible(t)){++status.released;e={};continue;}
            auto p=position(t);if(!p||!finite(*p)){++status.released;e={};continue;}
            const float d=length(center-*p);
            if(!std::isfinite(d)||d>s.reach){++status.released;e={};continue;}
            const bool inside=d<=s.core;
            if(!inside||!e.inside){e.since=now;e.inside=inside;}
            const auto elapsed=std::chrono::duration<float>(now-e.since).count();
            if(!steer(t,containment(s,e.anchor,*p)))return false;
            if(s.core_behaviour!=CoreBehaviour::Accumulate&&inside&&!e.crushed&&elapsed>=s.crush_seconds){

                if(crush(t))++status.damage_requests;else ++status.damage_unavailable;
                e.crushed=true;e.since=now;
            }
            if(s.core_behaviour!=CoreBehaviour::Accumulate&&inside&&e.crushed&&std::chrono::duration<float>(now-e.since).count()>=s.hold_seconds){

                if(erase(t))++status.swallowed;else {++status.failed_removals;retry_later(t.id,now);}
                e={};continue;
            }
            if(e.crushed||s.core_behaviour==CoreBehaviour::Accumulate)++status.held;else {++status.crushing;status.compression=std::max(status.compression,std::clamp(elapsed/s.crush_seconds,0.f,1.f));}
        }
        return true;
    }
};
}
