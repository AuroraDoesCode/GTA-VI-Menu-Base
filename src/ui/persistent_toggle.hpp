#pragma once
#include <cstdint>

namespace aurora::ui {


struct PersistentToggle {
    bool selected = false, explicit_choice = false, available = false;
    bool reported = false, submitted = false, matched = false;
    std::uint64_t target_low = 0, target_high = 0;
    void select(bool value) noexcept {
        selected = value; explicit_choice = true; submitted = false; matched = false;
    }
    void observe(bool ready, bool value, std::uint64_t low, std::uint64_t high) noexcept {
        if (!ready) { available = false; submitted = false; return; }
        const bool changed = !available || low != target_low || high != target_high;
        available = true; reported = value; target_low = low; target_high = high;
        if (changed) { submitted = false; matched = false; }
        if (!explicit_choice) { selected = value; return; }
        if (selected == reported) { matched = true; submitted = false; }
        else if (matched) { matched = false; submitted = false; }
    }


    bool needs_request() const noexcept {
        return explicit_choice && available && selected != reported && !submitted;
    }
    void attempted() noexcept { submitted = true; }
    bool pending() const noexcept { return explicit_choice && (!available || selected != reported); }
};


template<class Target,class... Toggles>
bool change_vehicle_scope(Target& stored,const Target& next,Toggles&... toggles) noexcept {
    if(stored==next)return false;
    stored=next;
    ((toggles=PersistentToggle{}),...);
    return true;
}
}
