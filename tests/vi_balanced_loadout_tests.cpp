#include "games/gta_vi/features/weapons/balanced_loadout.hpp"
#include "games/gta_vi/features/weapons/reference_catalogue.hpp"
#include <cstdlib>
#include <iostream>
using namespace aurora::vi::weapons;
void check(bool b) { if (!b) std::abort(); }
int main() {
    std::vector<Entry> catalogue;
    for (std::size_t c=0;c<classes.size();++c) {
        for(int i=0;i<3;++i) catalogue.push_back({std::to_string(c)+"/"+std::to_string(i),c});
    }
    const auto full=balanced_preview(catalogue);
    check(full.size()==12);
    for(std::size_t i=0;i<full.size();++i) {
        check(full[i].category==i%6);
        check(full[i].name==std::to_string(i%6)+"/"+std::to_string(i/6));
    }
    check(balanced_preview(catalogue,0).empty());
    check(balanced_preview({}).empty());
    check(balanced_preview(catalogue,100).size()==18);
    const auto sparse=balanced_preview({{"a",0},{"a",1},{"b",4},{"",5},{"bad",6},{"c",4}});
    check(sparse.size()==3);
    check(sparse[0].name=="a"&&sparse[1].name=="b"&&sparse[2].name=="c");
    check(balanced_preview(catalogue,1).front().category==0);
    const auto parsed = parse_display_names("  First \r\n\n\tSecond\t\n  ", 2);
    check(parsed.size() == 2 && parsed[0].name == "First" && parsed[1].name == "Second");
    check(parsed[0].category == 2 && parsed[1].category == 2);
    check(parse_display_names("invalid", classes.size()).empty());
    check(parse_display_names("\n \t\r\n", 0).empty());
    check(parse_display_names("last", 0).front().name == "last");
    check(balanced_preview(parse_display_names("same\nsame\nother", 0)).size() == 2);
    auto reference = reference_catalogue();
    check(reference.size() == reference_labels.size());
    std::array<int,6> counts{};
    std::vector<Entry> dedup;
    merge_display_entries(dedup, reference);
    check(dedup.size() == reference.size());
    for (const auto& entry : reference) { check(entry.category < classes.size()); ++counts[entry.category]; }
    for (int count : counts) check(count >= 2);
    check(balanced_preview(reference).size() == 12);
    check(filter_catalogue(reference, -1, "").size() == reference.size());
    check(filter_catalogue(reference, 0, "").size() == static_cast<std::size_t>(counts[0]));
    check(!filter_catalogue(reference, 0, "PISTOL").empty());
    check(filter_catalogue(reference, -1, "zznotfoundzz").empty());
    const auto size = reference.size();
    merge_display_entries(reference, {{fold_label(reference.front().name), 1}, {"Custom display label", 3}, {"", 0}, {"Invalid", 6}});
    check(reference.size() == size + 1);
    check(filter_catalogue(reference, 3, "custom display").size() == 1);
    std::cout<<"Balanced display selection tests passed\n";
}
