#pragma once
#include "games/common/gta_v_player_features.hpp"
#include <chrono>
namespace aurora::v_player {

class StreamController {
    using Clock=std::chrono::steady_clock;
    PlayerAction action_{};
    uint64_t ped_=0;uint32_t model_=0;int player_=-1;
    Clock::time_point deadline_{};
    bool pending_=false,requested_=false,cancel_=false;
    int last_clip_=-1;uint64_t clip_ped_=0;uint32_t clip_model_=0;int clip_player_=-1;
    const char* status_="No player streaming request";
    static uint64_t ptr(std::string_view s){return reinterpret_cast<uintptr_t>(s.data());}
    bool same(const GameSnapshot& s,int id)const{return s.player_valid&&s.writes_enabled&&s.health>0&&!s.in_vehicle&&s.ped_low==ped_&&s.model==model_&&id==player_;}
    template<class N> void release(N& n){if(!requested_)return;if(action_.kind==ActionKind::ChangeModel)n.invoke(h::release_model,{action_.target_hash});else {const auto& a=activities::activities[unsigned(action_.x)];n.invoke(action_.kind==ActionKind::PlayClip?h::release_dict:h::release_walk,{ptr(a.identifier)});}requested_=false;}
    void end(const char* reason){pending_=requested_=cancel_=false;status_=reason;}
public:
    static bool handles(ActionKind k){return k==ActionKind::ChangeModel||k==ActionKind::PlayClip||k==ActionKind::ApplyWalkingStyle||k==ActionKind::ResetWalkingStyle||k==ActionKind::StopClip||k==ActionKind::CancelPlayerStream;}
    bool busy()const{return pending_;}
    void publish(GameSnapshot& s)const{s.player_stream_busy=pending_;s.player_stream_status=status_;}
    void abandon(){end("Player streaming context reset");last_clip_=-1;}
    bool request(PlayerAction a,const GameSnapshot& s,int id){
        if(a.kind==ActionKind::CancelPlayerStream){if(!pending_)return false;cancel_=true;return true;}
        if(pending_||!s.player_valid||!s.writes_enabled||s.health<=0||s.in_vehicle)return false;
        switch(a.kind){
        case ActionKind::ChangeModel:if(!s.model_change_available||!a.target_hash||a.target_hash==s.model)return false;break;
        case ActionKind::PlayClip:case ActionKind::ApplyWalkingStyle:{if(!whole(a.x,0,float(activities::activities.size()-1)))return false;const auto& item=activities::activities[unsigned(a.x)];if(a.kind==ActionKind::PlayClip?(!s.clip_available||item.kind!=activities::ActivityKind::Clip||!appearance::valid(a.playback)):(!s.walk_available||item.kind!=activities::ActivityKind::Walk))return false;break;}
        case ActionKind::ResetWalkingStyle:if(!s.walk_available)return false;break;
        case ActionKind::StopClip:if(!s.clip_available||last_clip_<0||clip_ped_!=s.ped_low||clip_model_!=s.model||clip_player_!=id)return false;break;
        default:return false;}
        action_=a;ped_=s.ped_low;model_=s.model;player_=id;deadline_=Clock::now()+std::chrono::seconds(5);pending_=true;requested_=cancel_=false;status_="Player request queued";return true;
    }

    template<class N> int tick(N& n,const GameSnapshot& s,int id,bool story,Clock::time_point now=Clock::now()){
        if(last_clip_>=0&&(!s.player_valid||s.ped_low!=clip_ped_||s.model!=clip_model_||id!=clip_player_))last_clip_=-1;
        if(!pending_)return 0;
        if(!story||!same(s,id)||cancel_||now>=deadline_){if(story&&s.player_valid)release(n);end("Player request cancelled, target changed or timed out");return -1;}
        const auto k=action_.kind;
        if(k==ActionKind::StopClip){const auto& a=activities::activities[unsigned(last_clip_)];bool ok=bool(n.invoke(h::stop_clip,{ped_,ptr(a.identifier),ptr(a.clip),fc(4.f)}));if(ok)last_clip_=-1;end(ok?"Clip stop dispatched":"Clip stop failed");return ok?2:-1;}
        if(k==ActionKind::ResetWalkingStyle){bool ok=bool(n.invoke(h::reset_walk,{ped_,fc(.25f)}));end(ok?"Walking style reset dispatched":"Walking style reset failed");return ok?2:-1;}
        if(k==ActionKind::ChangeModel){auto target=action_.target_hash;
            if(!requested_){if(integer(n,h::model_in_cd,{target})!=1||integer(n,h::model_valid,{target})!=1||integer(n,h::model_ped,{target})!=1||!n.invoke(h::request_model,{target})){end("Character model refused");return -1;}requested_=true;status_="Streaming character model";return 0;}
            auto loaded=integer(n,h::model_loaded,{target});if(!loaded){release(n);end("Model stream read failed");return -1;}if(*loaded!=1)return 0;
            bool ok=bool(n.invoke(h::set_model,{uint64_t(uint32_t(id)),target}));release(n);auto new_ped=integer(n,h::ped_id);auto readback=new_ped&&*new_ped>0?integer(n,h::entity_model,{uint64_t(uint32_t(*new_ped))}):std::nullopt;const bool matched=readback&&uint32_t(*readback)==target;end(!ok?"Character model write failed":matched?"Character model readback matched":"Character model dispatched; check appearance");return !ok?-1:matched?1:2;
        }
        const auto& a=activities::activities[unsigned(action_.x)];const bool clip=k==ActionKind::PlayClip;const auto name=ptr(a.identifier);
        if(!requested_){if((clip&&integer(n,h::dict_exists,{name})!=1)||!n.invoke(clip?h::request_dict:h::request_walk,{name})){end("Activity asset refused");return -1;}requested_=true;status_="Streaming activity asset";return 0;}
        auto loaded=integer(n,clip?h::dict_loaded:h::walk_loaded,{name});if(!loaded){release(n);end("Activity stream read failed");return -1;}if(*loaded!=1)return 0;
        bool ok=clip?bool(n.invoke(h::play_clip,{ped_,name,ptr(a.clip),fc(a.blend_in),fc(a.blend_out),uint64_t(uint32_t(action_.playback.custom?action_.playback.duration_ms:a.duration_ms)),uint64_t(uint32_t(appearance::clip_flags(a.flags,action_.playback))),fc(action_.playback.custom?action_.playback.rate:1.f),0,0,0})):bool(n.invoke(h::set_walk,{ped_,name,fc(.25f)}));
        if(clip&&ok){last_clip_=int(action_.x);clip_ped_=ped_;clip_model_=model_;clip_player_=id;}
        release(n);end(ok?"Activity dispatched; effect not read back":"Activity dispatch failed");return ok?2:-1;
    }
};
}
