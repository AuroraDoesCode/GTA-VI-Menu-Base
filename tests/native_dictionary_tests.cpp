#include "native_dictionary.hpp"
#include <iostream>
#include <stdexcept>
#include <array>
using namespace aurora;
using namespace aurora::native_dictionary;
void check(bool value, const char* why) { if (!value) throw std::runtime_error(why); }
int main() {
    for (auto [target, count] : std::array<std::pair<GameTarget, std::size_t>,3>{{{GameTarget::GtaVLegacy,6568},{GameTarget::GtaVEnhanced,6720},{GameTarget::GtaVI,6844}}}) {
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
        check(health>=1,"health entry"); check(wrappers==(target==GameTarget::GtaVI?3:0),"wrapper count");
    }
    check(entries(GameTarget::Unknown).empty(),"unknown isolation");
    std::cout << "All three reference dictionaries passed structural validation\n";
}
