#include "games/gta_vi/natives/native_dictionary.hpp"
#include <iostream>
#include <stdexcept>
#include <array>
#include <unordered_set>
using namespace aurora;
using namespace aurora::native_dictionary;
void check(bool value, const char* why) { if (!value) throw std::runtime_error(why); }
int main() {
    for (auto [target, count] : std::array<std::pair<GameTarget, std::size_t>,3>{{{GameTarget::GtaVLegacy,6568},{GameTarget::GtaVEnhanced,6720},{GameTarget::GtaVI,6829}}}) {
        auto all = entries(target); check(all.size()==count,"catalog count");
        std::size_t wrappers=0, health=0; std::string_view last;
        for (const auto& e: all) {
            check(last <= e.name_space,"namespace order"); last=e.name_space;
            check(e.name[0] && e.return_type[0],"required metadata");
            if (e.hash) { check(std::string_view(e.hash).size()==18 && hash_matches(e,e.hash),"canonical hash"); }
            else { ++wrappers; check(e.wrapper_of,"wrapper metadata"); }
            if (name_matches(e,"entity::get_entity_health")) { ++health; check(search_matches(e,"entity_health"),"search"); }
            std::string_view args(e.parameters);
            while (!args.empty()) { const auto end=args.find('\n'); const auto tab=args.find('\t'); check(end!=args.npos && tab!=args.npos && tab>0 && tab<end && tab+1<end,"parameter encoding"); args.remove_prefix(end+1); }
        }
        check(health>=1,"health entry"); check(wrappers==0,"wrapper count");
    }
    const auto rdr2 = entries(GameTarget::Rdr2);
    check(rdr2.size() == 7130, "RDR2 catalogue count");
    std::unordered_set<std::string_view> rdr2_hashes;
    std::string_view last_rdr2;
    bool rdr2_wait = false;
    for (const auto& e : rdr2) {
        check(last_rdr2 <= e.name_space, "RDR2 namespace order"); last_rdr2 = e.name_space;
        check(e.hash && hash_matches(e,e.hash) && rdr2_hashes.insert(e.hash).second, "RDR2 unique canonical hash");
        check(e.name[0] && e.return_type[0], "RDR2 required metadata");
        if (name_matches(e,"BUILTIN::WAIT")) rdr2_wait = true;
    }
    check(rdr2_wait, "RDR2 builtin reference");
    const auto vi = entries(GameTarget::GtaVI);
    std::unordered_set<std::string_view> vi_hashes;
    for (const auto& e : vi) check(vi_hashes.insert(e.hash).second, "VI unique reference hashes");
    for (auto target : {GameTarget::GtaVLegacy, GameTarget::GtaVEnhanced}) {
        for (const auto& e : entries(target)) check(!vi_hashes.contains(e.hash), "VI/V reference hash isolation");
    }
    auto has = [](GameTarget target, std::string_view name) {
        for (const auto& e : entries(target)) if (name_matches(e,name)) return true;
        return false;
    };
    for (auto name : {"PED::SET_PED_COMPONENT_VARIATION", "PED::SET_PED_PROP_INDEX", "PED::GET_PED_DRAWABLE_VARIATION"}) {
        check(has(GameTarget::GtaVLegacy,name), "Legacy clothing reference exists");
        check(has(GameTarget::GtaVEnhanced,name), "Enhanced clothing reference exists");
        check(!has(GameTarget::GtaVI,name), "VI does not inherit V clothing names");
    }
    check(has(GameTarget::GtaVI,"PLAYER::VI_REQUEST_PED_OUTFIT_ASYNC"), "VI outfit metadata present");
    check(has(GameTarget::GtaVI,"MISC::_GET_PED_CURRENT_OUTFIT_HASH"), "VI outfit read metadata present");
    check(entries(GameTarget::Unknown).empty(),"unknown isolation");
    std::cout << "All four reference dictionaries passed structural validation\n";
}
