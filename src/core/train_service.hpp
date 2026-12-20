#pragma once
#include "core/trainer.hpp"
#include <exception>

namespace iv {
// The backend supplies native identity checking, telemetry and writes. Keep
// ownership pruning, failure isolation and scheduling shared with host tests.
template<class Valid,class Sample,class Write>
std::optional<std::string> serviceTrains(std::vector<TrainRecord>& trains,float elapsed,Valid valid,Sample sample,Write write) {
    std::optional<std::string> message;
    for(auto it=trains.begin();it!=trains.end();) {
        auto& t=*it;
        try {
            if(!valid(t)) {
                it=trains.erase(it);
                message="A tracked train no longer exists; ownership and speed control removed.";
                continue;
            }
            t.measured=sample(t.handle);
            auto next=t.motion;
            if(auto request=next.step(elapsed,t.measured)) {
                write(t.handle,*request);
                t.motion=next;
            }
        } catch(const std::exception& e) {
            // A bad train must not prevent control of others. Never keep issuing
            // failed writes; the user can retry with an explicit motion command.
            t.measured.reset();
            if(t.motion.mode!=TrainMode::Fault)
                message="Train #"+std::to_string(t.serial)+" motion update failed: "+e.what();
            t.motion.fail();
        }
        ++it;
    }
    return message;
}
}
