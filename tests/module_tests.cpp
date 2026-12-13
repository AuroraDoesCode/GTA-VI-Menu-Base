#include "games/gta_vi/natives/module_selection.hpp"
#include <cassert>
#include <cstdio>
using namespace aurora::native;
int main(){
    assert(!candidate_image(0x6B149A6D,48062464,true));
    assert(candidate_image(expected_build,184995840,true));
    assert(!candidate_image(expected_build,184995840,false));
    assert(!candidate_image(expected_build,48062464,true));
    ModuleSelection s{};
    s.consider(0x10000,0x6B149A6D,48062464,true);assert(!s.selected());
    s.consider(0x20000,expected_build,184995840,true);assert(s.selected()==0x20000);
    s.consider(0x20000,expected_build,184995840,true);assert(s.selected()==0x20000);
    s.consider(0x30000,expected_build,184995840,true);assert(s.ambiguous&&!s.selected());
    s.consider(0x20000,expected_build,184995840,true);assert(!s.selected());
    std::puts("module selection tests passed");
}
