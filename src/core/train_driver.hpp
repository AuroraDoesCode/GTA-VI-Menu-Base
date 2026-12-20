#pragma once
#include "core/train_motion.hpp"
namespace iv {
struct TrainKeys {
    bool available{},throttle{},brake{},emergency{},reverse{},exit{},camera{};
};
struct ManualTrain {
    float speed{}; // nonnegative magnitude
    TrainRates rates{};
    bool reverse{},reverseHeld{},cameraHeld{},chase{};
    bool exitRequested{};
    TrainWrite step(TrainKeys keys,float elapsed,std::optional<float> measured) {
        if(!TrainMotion::validRates(rates.acceleration,rates.braking)||!std::isfinite(speed)||speed<0.f) {
            speed=0;exitRequested=true;return {0.f,0.f};
        }
        const float dt=std::isfinite(elapsed)?std::clamp(elapsed,0.f,.25f):0.f;
        const bool stopped=speed<=.05f&&TrainMotion::validSample(measured)&&std::abs(*measured)<=.25f;
        if(keys.available&&keys.reverse&&!reverseHeld&&stopped) reverse=!reverse;
        if(keys.available&&keys.camera&&!cameraHeld) chase=!chase;
        reverseHeld=keys.reverse;cameraHeld=keys.camera;
        if(keys.available&&keys.exit) exitRequested=true;
        // Closing focus/menu input brakes instead of carrying stale throttle.
        if(exitRequested||(keys.available&&keys.emergency))speed=0.f;
        else if(!keys.available||keys.brake) {
            if(TrainMotion::validSample(measured))speed=std::min(speed,std::abs(*measured));
            speed=std::max(0.f,speed-rates.braking*dt);
        } else if(keys.throttle) {
            const double next=double(speed)+double(rates.acceleration)*dt;
            speed=static_cast<float>(std::min(next,double(std::numeric_limits<float>::max())));
        }
        const float signedSpeed=reverse?-speed:speed;
        return {signedSpeed,signedSpeed};
    }
};
}
