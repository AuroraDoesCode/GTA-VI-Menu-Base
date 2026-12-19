#include "ui/dashboard_layout.hpp"
#include "ui/quick_navigation.hpp"
#include "ui/page_navigation.hpp"
#include "games/gta_vi/catalogues/reference_browser.hpp"
#include "games/gta_vi/catalogues/vehicle_models.hpp"
#include "games/gta_vi/features/weapons/display_names.hpp"
#include "games/gta_vi/features/vehicle/garage.hpp"
#include <cassert>
#include <iostream>
#include <set>
#include <limits>
using namespace aurora;
int main() {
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
    const auto ordered = ordered_vehicle_catalog(2, recent);
    assert(ordered.size() == recent.size());
    for (std::size_t i = 0; i < ordered.size(); ++i) assert(ordered[i]->key == recent[i]);
    assert(ordered_vehicle_catalog(0, recent).size() == std::size(vehicle_catalog));
    assert(ordered_vehicle_catalog(2, {0, first.key, first.key}).size() == 1);
    using namespace aurora::vi::weapons;
    assert(display_name(0).empty());
    for (std::size_t i = 0; i < display_names.size(); ++i) {
        assert(!display_names[i].name.empty());
        assert(display_name(display_names[i].hash) == display_names[i].name);
        if (i) assert(display_names[i-1].hash < display_names[i].hash);
    }
    for (auto width : {592.f, 800.f, 1240.f}) for (auto height : {312.f, 550.f, 760.f}) {
        auto layout = dashboard_layout(width, height, 86.f);
        assert(layout.left + layout.width == layout.right);
        assert(layout.content_top + layout.content_height + 8.f == layout.footer);
        assert(layout.header < layout.content_top && layout.right < width);
    }
    using namespace aurora::ui;
    assert(matches(destinations[16], "VEHICLE tuning", true, false));
    assert(!matches(destinations[16], "VEHICLE tuning", false, false));
    assert(matches(destinations[16], "  speed\t power  ", true, false));
    assert(!matches(destinations[16], "weapon", true, false));
    assert(matches(destinations[12], "armory", true, false));
    assert(!matches(destinations[18], "console", true, false));
    assert(matches(destinations[18], "console", false, true));
    assert(matches(destinations[0], "", false, false));
    assert(matches(destinations[0], "   ", false, false));
    std::set<std::string_view> labels;
    for (const auto& dest : destinations) {
        assert(dest.page >= 0 && nav_page(dest.page) != nullptr);
        assert(labels.insert(dest.label).second);
    }
    assert(destinations.size() == 50);
    const auto* banking=destination("Player / Banking");
    assert(banking&&banking->page==1&&banking->group==0&&banking->tab==4);
    assert(matches(*banking,"BuckMe bank",true,false)&&!matches(*banking,"BuckMe",false,false));
    const auto* custom=destination("Vehicles / Customisation");
    assert(custom&&custom->page==2&&custom->group==6);
    assert(matches(*custom,"neon parts",true,false));
    assert(!matches(*custom,"neon",false,false));
    assert(nav_visible(*nav_page(11),false));
    assert(matches(*destination("Visuals"),"journey",false,false));
    assert(matches(*destination("Vehicles / Garage"), "saved builds", true, false));
    assert(!matches(*destination("Vehicles / Garage"), "saved builds", false, false));
    std::set<int> page_ids;
    int vi_count = 0, other_count = 0, rdr2_count = 0;
    for (const auto& nav : nav_pages) {
        assert(page_ids.insert(nav.id).second);
        assert(nav_page(nav.id) == &nav);
        assert(nav.group >= 0 && nav.group < 4);
        vi_count += nav_visible(nav,true);
        other_count += nav_visible(nav,false);
        rdr2_count += nav_visible(nav,false,true);
        assert(nav_glyph(nav,false) && nav_glyph(nav,true));
    }
    assert(vi_count == 16 && other_count == 11 && rdr2_count == 13);
    for (const auto [vi, rdr2] : {std::pair{true,false}, std::pair{false,false}, std::pair{false,true}}) {
        int previous=-1;
        for (const auto& nav : nav_pages) if(nav_visible(nav,vi,rdr2)) {
            assert(nav.group>=previous); previous=nav.group;
        }
    }
    assert(nav_page(10)->group==1 && nav_page(17)->group==1);
    assert(!nav_visible(*nav_page(8),true));
    assert(nav_visible(*nav_page(8),false,true));
    assert(matches(*destination("Locations"),"landmark",true,false));
    assert(teleport_destination_view(*destination("Locations"),true)==TeleportLocations);
    assert(teleport_destination_view(*destination("Locations / Saved"),true)==TeleportBookmarks);
    assert(teleport_destination_view(*destination("Player / Teleport"),true)==TeleportCoordinates);
    assert(teleport_destination_view(*destination("Locations"),false)==-1);
    assert(teleport_destination_view(*destination("Peds"),true)==-1);
    assert(!nav_page(-1) && nav_page(11) && nav_page(12) && nav_page(13) && nav_page(14) && nav_page(15) && nav_page(19) && !nav_page(20));
    assert(std::string_view(nav_label(*nav_page(2),true)) == "Mounts & wagons");
    assert(nav_glyph(*nav_page(2),true)->name == "horse");
    assert(nav_visible(*nav_page(14),true) && nav_visible(*nav_page(14),false) && !nav_visible(*nav_page(14),false,true));
    assert(matches(*destination("Sandbox"),"black hole",false,false) && !matches(*destination("Sandbox"),"black hole",false,false,true));
    assert(matches(*destination("Mounts & wagons"),"horse",false,false,true));
    assert(!matches(*destination("Vehicles"),"",false,false,true));
    assert(!matches(*destination("Mounts & wagons"),"",true,false));
    assert(matches(*destination("Locations"),"landmark",false,false,true));
    assert(!nav_visible(*nav_page(10),false,true)&&!nav_visible(*nav_page(10),true)&&!nav_visible(*nav_page(16),true));
    assert(sandbox_destination_view(*destination("Peds"),true)==SandboxPeds);
    assert(sandbox_destination_view(*destination("Objects"),true)==SandboxObjects);
    assert(matches(*destination("Peds"),"character",true,false)&&matches(*destination("Objects"),"asset",true,false));
    assert(matches(*destination("Sandbox / Peds & animals"),"spawn",false,false));
    assert(sandbox_destination_view(*destination("Sandbox / Physics"),false)==SandboxPhysics);
    assert(!matches(*destination("Sandbox / Objects"),"",false,false,true));
    for(int id : {15,17,18,19}) {assert(nav_visible(*nav_page(id),true)); assert(!nav_visible(*nav_page(id),false)); assert(!nav_visible(*nav_page(id),false,true));}
    assert(destination("Peds / Appearance profiles")->page == 1);
    assert(destination("Peds / Animations")->page == 15);
    assert(destination("Player / Appearance / Wardrobe")->group == 2);
    assert(aurora::vi::reference::catalogue(15).size() == aurora::vi::reference::catalogue(10,1).size());
    assert(!matches(*destination("Locations / Saved"),"",false,false,true));
    assert(matches(*destination("Weapons"),"armory",false,false,true));
    assert(!matches(*destination("Player / Weapons"),"",false,false,true));
    assert(aurora::icons::find("fa-star") == aurora::icons::find("star"));
    assert(!aurora::icons::find("not-a-real-icon"));
    for (std::size_t j=0;j<aurora::icons::solid.size();++j) {
        const auto& glyph = aurora::icons::solid[j];
        assert(aurora::icons::find(glyph.name) == &glyph);
        assert(glyph.codepoint >= 0xe000 && glyph.codepoint <= 0xf8ff);
        if (j) assert(aurora::icons::solid[j-1].name < glyph.name);
    }
    assert(nav_width(592) == 86 && nav_width(1240) == 182);
    assert(matches(destinations[19], "landmark", true, false));
    assert(!matches(destinations[19], "landmark", false, false));
    assert(matches(destinations[22], "scenario", true, false));
    namespace ref = aurora::vi::reference;
    assert(ref::catalogue(8).size() == 1414);
    assert(ref::catalogue(9).size() == 6311);
    assert(ref::catalogue(10,0).size() == 2497);
    assert(ref::catalogue(10,1).size() == 1424);
    assert(ref::scenario_hash({"scenario 04616FAE", "Lying Down", ""}) == 0x04616FAEu);
    assert(ref::scenario_hash({"Kneel scenario 0A7E6674", "Kneel & Squat", ""}) == 0x0A7E6674u);
    assert(ref::scenario_hash({"Arms Crossed (Female, Male) #1", "Stand", ""}) == 0);
    std::size_t playable_scenarios = 0;
    for (const auto& row : ref::animations) playable_scenarios += ref::scenario_hash(row) != 0;
    assert(playable_scenarios == 691);
    const auto playable = ref::filter(ref::catalogue(10,1), "", {}, true);
    assert(playable.size() == playable_scenarios);
    for (auto index : playable) assert(ref::scenario_hash(ref::animations[index]) != 0);
    assert(ref::filter(ref::catalogue(10,1), "Arms Crossed", {}, true).empty());
    assert(ref::catalogue(0).empty());
    for (const auto& [page,tab] : {std::pair{8,0},std::pair{9,0},std::pair{10,0},std::pair{10,1}}) {
        const auto rows = ref::catalogue(page,tab);
        const auto cats = ref::categories(rows);
        assert(!cats.empty());
        assert(std::is_sorted(cats.begin(),cats.end()));
        assert(std::adjacent_find(cats.begin(),cats.end()) == cats.end());
        assert(ref::filter(rows,"",{}).size() == rows.size());
        assert(ref::filter(rows,"__no_such_reference_label__",{}).empty());
        for (const auto cat : cats) {
            const auto found = ref::filter(rows,"",cat);
            assert(!found.empty());
            for (const auto index : found) assert(rows[index].category == cat);
        }
    }
    const auto found = ref::filter(ref::catalogue(8),"AMBROSIA hill",{});
    assert(!found.empty());
    assert(ref::catalogue(8)[found.front()].name == "Ambrosia Hill");
    const auto pos = ref::location_positions[found.front()];
    assert(pos.x == -3450.3f && pos.y == 5626.2f);
    for (const auto p : ref::location_positions) assert(std::isfinite(p.x) && std::isfinite(p.y));
    float coords[3]{pos.x,pos.y,20.f};
    assert(!ref::coordinates_confirmed(coords,false));
    assert(ref::coordinates_confirmed(coords,true));
    coords[2] = std::numeric_limits<float>::quiet_NaN();
    assert(!ref::coordinates_confirmed(coords,true));
    assert(ref::filter(ref::catalogue(9),"247 chug",{}).size() > 0);
    namespace garage = aurora::vi::garage;
    garage::Collection garage_profiles;
    garage::Build build; build.name="Purple cruiser"; build.model=first.key; build.plate="AURORA"; build.notes="Quoted \"design\"";
    assert(garage_profiles.put(build));
    assert(!garage_profiles.put(build));
    auto duplicate=build; duplicate.name="PURPLE CRUISER";
    assert(!garage_profiles.put(duplicate));
    auto bad=build; bad.model=0; assert(!garage_profiles.put(bad));
    bad=build; bad.primary[0]=2; assert(!garage_profiles.put(bad));
    bad=build; bad.notes="bad\nline"; assert(!garage_profiles.put(bad));
    build.name="Night drive"; assert(garage_profiles.put(build,0));
    assert(!garage_profiles.put(build,99));
    std::ostringstream saved; assert(garage::write(saved,garage_profiles));
    std::istringstream restored(saved.str()); garage::Collection roundtrip;
    assert(garage::read(restored,roundtrip)); assert(roundtrip.builds==garage_profiles.builds);
    std::istringstream malformed("AURORA_VI_GARAGE 1\ninvalid\n");
    assert(!garage::read(malformed,roundtrip)); assert(roundtrip.builds==garage_profiles.builds);
    assert(roundtrip.erase(0)); assert(!roundtrip.erase(0));
    std::cout << "Local garage validation, update, persistence and deletion passed\n";
    std::cout << "Navigation: 49 destinations, 16 VI pages / 11 GTA V pages / 13 RDR2 pages; nested teleport views and contiguous groups passed\n";
    std::cout << "327 unique models, 24 classes, collection and shell layout tests passed\n";
}
