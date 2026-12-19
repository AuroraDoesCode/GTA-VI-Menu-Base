#pragma once



#include <cstdint>

namespace aurora::rdr2::typed {

struct ScrVector {
    alignas(8) float x{};
    alignas(8) float y{};
    alignas(8) float z{};
};
static_assert(sizeof(ScrVector) == 24 && alignof(ScrVector) == 8);

namespace natives {
using Any = std::int32_t;
using BOOL = std::int32_t;
using Hash = std::int32_t;
using Entity = std::int32_t;
using Ped = Entity;
using Vehicle = Entity;
using Object = Entity;
using ScrHandle = Entity;
using Player = std::int32_t;
using Blip = std::int32_t;
using Cam = std::int32_t;
using FireId = std::int32_t;
using Interior = std::int32_t;
using Pickup = std::int32_t;
using AnimScene = std::int32_t;
using ItemSet = std::int32_t;
using PersChar = std::int32_t;
using PopZone = std::int32_t;
using Prompt = std::int32_t;
using PropSet = std::int32_t;
using Volume = std::int32_t;
using Vector3 = ScrVector;
}
}
