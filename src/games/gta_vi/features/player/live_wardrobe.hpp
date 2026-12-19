#pragma once
#include <cstdint>
namespace aurora::vi::wardrobe {
struct Request { std::uint32_t item=0; };
struct Status {
    bool available=false, busy=false;
    std::uint32_t item=0;
    const char* message="Live wardrobe unavailable";
    std::uint64_t completion=0;bool confirmed=false;
};
struct Owner {
    std::uint64_t lo=0,hi=0,model=0;
    bool operator==(const Owner&) const=default;
};
struct Key { std::uint64_t lo=0; std::uint32_t hi=0; };


class Controller {
    enum class Phase { Idle, Prepare, Stream, Verify } phase_=Phase::Idle;
    Owner owner_{}; Key key_{}; std::uint32_t item_=0;
    std::uint64_t start_=0, next_request_=0;
    const char* message_="Select a clothing item";
    std::uint64_t completion_=0;bool confirmed_=false;
    void finish(const char* text,bool confirmed=false) noexcept { phase_=Phase::Idle; message_=text;confirmed_=confirmed;++completion_; }
public:
    Status status(bool ready) const noexcept { return {ready,phase_!=Phase::Idle,item_,ready?message_:"Live wardrobe unavailable (build, native or player checks)",completion_,confirmed_}; }
    bool submit(Request r, Owner owner, std::uint64_t now) noexcept {
        if(phase_!=Phase::Idle||!r.item||(!owner.lo&&!owner.hi)||!owner.model)return false;
        item_=r.item; owner_=owner; key_={};start_=now;next_request_=now;phase_=Phase::Prepare;message_="Wardrobe request queued";return true;
    }
    void cancel() noexcept { if(phase_!=Phase::Idle)finish("Wardrobe request cancelled"); }
    template<class Api> void tick(Api& api, Owner owner, std::uint64_t now, bool safe) noexcept {
        if(phase_==Phase::Idle)return;
        if(!safe||owner!=owner_||now<start_){finish("Wardrobe cancelled: player or session changed");return;}
        if(now-start_>10000){finish(phase_==Phase::Verify?"Equip accepted, appearance readback not confirmed":"Wardrobe asset streaming timed out");return;}
        if(phase_==Phase::Prepare){
            const int before=api.worn(owner,item_);
            if(before<0){finish("Cannot read current MetaPed appearance");return;}
            if(before==1){finish("Item already present on character",true);return;}
            if(api.build(owner,item_,key_)!=1||static_cast<std::uint32_t>(key_.lo)!=item_){finish("No valid clothing key for current character");return;}
            phase_=Phase::Stream; message_="Streaming clothing asset";
        }
        if(phase_==Phase::Stream){
            const int resident=api.resident(key_);
            if(resident<0){finish("Clothing residency check failed");return;}
            if(!resident){if(now>=next_request_){if(api.request(key_)!=1){finish("Game refused clothing stream request");return;}next_request_=now+1000;}return;}
            if(api.wear(owner,key_)!=1){finish("Game refused clothing equip");return;}
            phase_=Phase::Verify;start_=now;message_="Equip accepted; checking appearance";return;
        }
        if(phase_==Phase::Verify){const int seen=api.worn(owner,item_);if(seen==1)finish("Confirmed: item present in live MetaPed components",true);else if(seen<0)finish("Equip accepted; appearance readback unavailable");}
    }
};
}
