#pragma once
#include "core/trainer.hpp"
#include <cmath>
#include <cstdint>

namespace iv::teleportation {
inline bool positionValid(Vec3 v) {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z)
        && std::abs(v.x) <= 10000.f && std::abs(v.y) <= 10000.f
        && v.z >= -200.f && v.z <= 2000.f;
}
// The IV SDK declares GET_GROUND_Z_FOR_3D_COORD as ScriptAny, not b8.
// Its teleport sample uses the nonzero output value without trusting that result.
// A genuine zero height is accepted only with an explicit success return.
inline bool groundSampleValid(float z,float probe,std::uint32_t result) {
    return std::isfinite(z)&&z>=-200.f&&z<=2000.f&&z<=probe+.5f
        && (z!=0.f||result==1u);
}
inline bool nearbyRoadValid(Vec3 waypoint,Vec3 node) {
    if(!positionValid(node)) return false;
    const float dx=node.x-waypoint.x,dy=node.y-waypoint.y;
    // Do not unexpectedly send the player to a road on another island.
    return dx*dx+dy*dy <= 100.f*100.f;
}
}
