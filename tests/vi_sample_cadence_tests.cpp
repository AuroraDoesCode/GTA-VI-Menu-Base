#include "games/gta_vi/natives/sample_cadence.hpp"
#include <cassert>
int main() {
    aurora::vi_sampling::Cadence c;
    assert(c.accept(1000, 60));
    assert(!c.due(1249));

    assert(c.due(1250));
    assert(c.due(1251));
    assert(c.accept(1252, 75));
    assert(!c.due(1501));

    assert(!c.accept(1502, 75));
    assert(c.due(1503));
    assert(c.accept(1503, 76));
    assert(!c.accept(1504, 77));
    assert(!c.due(1400));
    assert(c.accept(1753, 90));
}
