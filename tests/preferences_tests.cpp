#include "preferences.hpp"
#include "composition_layout.hpp"
#include <cassert>
#include <iostream>
using namespace aurora;
int main() {
    Preferences p;
    p.glow=1.5f; p.closed_notices=true; p.speedometer=true;
    p.custom_accent=true; p.accent={.2f,.3f,.4f};
    p.bookmark_valid=true; p.bookmark={-100,200,6};
    p.favourites={vehicle_catalog[0].key,vehicle_catalog[12].key};
    p.autoload={"example.lua","test script.lua"};
    std::stringstream text; write_preferences(text,p);
    auto q=read_preferences(text);
    assert(q.glow==p.glow && q.closed_notices && q.speedometer && q.custom_accent);
    assert(q.accent==p.accent && q.bookmark_valid && q.bookmark==p.bookmark);
    assert(q.favourites==p.favourites && q.autoload==p.autoload);
    std::stringstream bad("glow 99\nbookmark 900000 0 1\naccent 2 0 0\nfavourite 0\nautoload ../oops.lua\nautoload test.txt\nnotices 7\n");
    auto b=read_preferences(bad);
    assert(b.glow==2 && !b.bookmark_valid && b.favourites.empty() && b.autoload.empty() && b.notices && !b.custom_accent);
    assert(speedometer_layout(1920,1080).y==984);
    assert(speedometer_layout(300,300).w==0);
    std::cout << "Preferences round trip, malformed input and speedometer geometry passed\n";
}
