#pragma once
#include <algorithm>
#include <cmath>
#include <optional>
#include <limits>

namespace iv {
// Signed speed in m/s on the train's native track direction. Telemetry may
// be magnitude-only; preserve the sign of the last command when using it.
enum class TrainMode { Native, Transition, Cruise, Hold, Fault };
struct TrainRates { float acceleration{2.f}, braking{4.f}; };
struct TrainWrite {
    float cruise{};
    std::optional<float> immediate; // absent: allow the game to handle stations
};
// Set cruise first, so an old nonzero target cannot undo an immediate brake.
template<class Cruise,class Immediate>
void dispatchTrainWrite(const TrainWrite& write,Cruise setCruise,Immediate setImmediate) {
    setCruise(write.cruise);
    if(write.immediate) setImmediate(*write.immediate);
}

class TrainMotion {
public:
    TrainMode mode{TrainMode::Native};
    float target{}, commanded{}, resume{10.f};
    float acceleration{2.f}, braking{4.f};

    static bool validRates(float accel,float decel) {
        return std::isfinite(accel)&&std::isfinite(decel)&&accel>0.f&&decel>0.f;
    }
    static bool validSample(std::optional<float> sample) {return sample&&std::isfinite(*sample);}
    float signedSample(std::optional<float> sample) const {
        if(!validSample(sample)) return commanded;
        // GET_CAR_SPEED is not assumed to expose a signed track direction.
        // Negative values are supported; for magnitude-only samples use the last command.
        const float direction=commanded!=0.f?commanded:(target!=0.f?target:resume);
        return std::copysign(std::abs(*sample),direction);
    }
    bool request(float desired,float accel,float decel,std::optional<float> sample) {
        if(!std::isfinite(desired)||!validRates(accel,decel)) return false;
        commanded=signedSample(sample);
        acceleration=accel;braking=decel;
        target=desired;
        if(desired!=0.f) resume=desired;
        mode=TrainMode::Transition;
        return true;
    }
    bool adjust(float delta,float accel,float decel,std::optional<float> sample) {
        if(!std::isfinite(delta)||!validRates(accel,decel)) return false;
        const float base=mode==TrainMode::Native||mode==TrainMode::Fault?signedSample(sample):target;
        // + / - adjust magnitude; braking a reversing train cannot send it forwards.
        const double magnitude=std::max(0.0,static_cast<double>(std::abs(base))+delta);
        if(magnitude>static_cast<double>(std::numeric_limits<float>::max())) return false;
        const float sign=base!=0.f?base:(resume!=0.f?resume:1.f);
        return request(std::copysign(static_cast<float>(magnitude),sign),accel,decel,sample);
    }
    void stopNow() {target=commanded=0.f;mode=TrainMode::Hold;}
    // Leave the last native cruise value in place; stop repeated writes.
    void relinquish() {target=commanded;mode=TrainMode::Native;}
    void fail() {mode=TrainMode::Fault;}
    std::optional<TrainWrite> step(float elapsed,std::optional<float> measured) {
        if(mode==TrainMode::Native||mode==TrainMode::Fault) return {};
        if(mode==TrainMode::Hold) return TrainWrite{0.f,0.f};
        if(mode==TrainMode::Cruise) {
            // Cruise-only updates let the train make its own station stops.
            // Cap a measured overspeed without forcing a stationary train to move.
            if(validSample(measured)&&std::abs(*measured)>std::abs(target)+.5f)
                return TrainWrite{target,target};
            return {}; // the last ramp update already set the cruise target
        }
        const double dt=std::isfinite(elapsed)?std::clamp(static_cast<double>(elapsed),0.0,.25):0.0;
        const bool reversing=commanded!=0.f&&target!=0.f&&std::signbit(commanded)!=std::signbit(target);
        const float goal=reversing?0.f:target;
        // If the game already slowed us below our ramp, never speed it back up
        // merely to follow the old braking trajectory (use only valid telemetry).
        if(std::abs(goal)<std::abs(commanded)&&validSample(measured)&&std::abs(*measured)<std::abs(commanded))
            commanded=std::copysign(std::abs(*measured),commanded);
        const bool slowing=std::abs(goal)<std::abs(commanded);
        const double diff=static_cast<double>(goal)-commanded;
        const double maxStep=dt*(slowing?braking:acceleration);
        if(std::abs(diff)<=maxStep) commanded=goal;
        else commanded=static_cast<float>(static_cast<double>(commanded)+std::copysign(maxStep,diff));
        if(commanded==target) mode=target==0.f?TrainMode::Hold:TrainMode::Cruise;
        // A reversal must issue a zero-speed update before accelerating the other way.
        return TrainWrite{commanded,commanded};
    }
};
inline const char* trainModeLabel(TrainMode mode) {
    switch(mode) {
    case TrainMode::Native:return "Native control";
    case TrainMode::Transition:return "Changing speed";
    case TrainMode::Cruise:return "Cruise target";
    case TrainMode::Hold:return "Stop hold";
    case TrainMode::Fault:return "Control failed";
    }
    return "Unknown";
}
}
