#include "dashboard_layout.hpp"
#include "vehicle_catalog.hpp"
#include <cassert>
#include <iostream>
#include <set>
using namespace aurora;
int main() {
    // Both GTA V editions use the same workspace routing, never the VI workspace.
    for (int page = -1; page <= 8; ++page) {
        const bool gameplay = page >= 1 && page <= 3;
        assert(uses_gta_v_gameplay_workspace(GameTarget::GtaVLegacy, page) == gameplay);
        assert(uses_gta_v_gameplay_workspace(GameTarget::GtaVEnhanced, page) == gameplay);
        assert(!uses_gta_v_gameplay_workspace(GameTarget::GtaVI, page));
        assert(!uses_gta_v_gameplay_workspace(GameTarget::Unknown, page));
    }
    static_assert(std::size(vehicle_catalog) == 327);
    static_assert(std::size(vehicle_class_names) == 24);
    std::set<std::uint64_t> keys;
    std::vector<std::uint64_t> favourites, recent;
    int counts[24]{};
    for (const auto& model : vehicle_catalog) {
        assert(keys.insert(model.key).second);
        const auto c = static_cast<int>(model.category);
        assert(c >= 0 && c < 24);
        ++counts[c];
        assert(vehicle_in_filter(model, 0, favourites, recent));
        for (int i = 0; i < 24; ++i)
            assert(vehicle_in_filter(model, i + 3, favourites, recent) == (c == i));
    }
    for (int count : counts) assert(count > 0);
    assert(counts[static_cast<int>(VehicleClass::Sports)] == 13);
    assert(counts[static_cast<int>(VehicleClass::Sedans)] == 34);
    const auto& first = vehicle_catalog[0];
    toggle_favourite(favourites, first.key);
    assert(vehicle_in_filter(first, 1, favourites, recent));
    toggle_favourite(favourites, first.key);
    assert(!vehicle_in_filter(first, 1, favourites, recent));
    for (auto& m : vehicle_catalog) remember_model(recent, m.key);
    assert(recent.size() == 24);
    remember_model(recent, first.key);
    assert(recent.front() == first.key && vehicle_in_filter(first, 2, favourites, recent));
    remember_model(recent, first.key);
    assert(recent.size() == 24 && std::count(recent.begin(), recent.end(), first.key) == 1);
    assert(find_vehicle_model(0) == nullptr);
    for (auto width : {592.f, 800.f, 1240.f}) for (auto height : {312.f, 550.f, 760.f}) {
        auto layout = dashboard_layout(width, height, 86.f);
        assert(layout.left + layout.width == layout.right);
        assert(layout.content_top + layout.content_height + 8.f == layout.footer);
        assert(layout.header < layout.content_top && layout.right < width);
    }
    std::cout << "327 unique models, 24 classes, collection and shell layout tests passed\n";
}
