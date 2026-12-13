#pragma once
#include <cstdint>


namespace aurora::enhanced {

struct ScrVector {
    alignas(8) float x{};
    alignas(8) float y{};
    alignas(8) float z{};
};
static_assert(sizeof(ScrVector) == 24 && alignof(ScrVector) == 8);
namespace natives {
using Any = std::int32_t;
using BOOL = std::int32_t;
using Hash = std::uint32_t;
using Entity = std::int32_t;
using Player = std::int32_t;
using FireId = std::int32_t;
using Interior = std::int32_t;
using Ped = Entity;
using Vehicle = Entity;
using Cam = std::int32_t;
using Object = Entity;
using Pickup = Object;
using Blip = std::int32_t;
using ScrHandle = Entity;
using Vector3 = ScrVector;
}
}
