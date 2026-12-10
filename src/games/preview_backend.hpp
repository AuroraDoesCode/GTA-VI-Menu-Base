#pragma once
#include "game_api.hpp"

namespace aurora {
// Deliberately no engine entry points, address discovery, or native ABI.
// This adapter exercises the common UI/SDK only; all gameplay requests fail closed.
class PreviewBackend final : public GamePort {
    GameTarget target_;
public:
    explicit constexpr PreviewBackend(GameTarget target) noexcept : target_(target) {}
    GameIdentity identity() const noexcept override { return {target_, BackendKind::Preview}; }
    GameSnapshot snapshot() const noexcept override {
        GameSnapshot s{};
        s.status = "UI/SDK preview: gameplay backend not implemented";
        s.action_status = "Gameplay unavailable in preview";
        s.vehicle_status = "Vehicle backend unavailable in preview";
        return s;
    }
    bool request_mission_hash() noexcept override { return false; }
};
} // namespace aurora
