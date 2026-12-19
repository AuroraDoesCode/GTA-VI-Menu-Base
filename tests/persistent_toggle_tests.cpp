#include "ui/persistent_toggle.hpp"
#include <cassert>
using aurora::ui::PersistentToggle;
int main() {
    PersistentToggle t;
    t.observe(false,false,0,0); assert(!t.needs_request());
    t.observe(true,false,1,0); assert(!t.selected && !t.needs_request());
    t.select(true); assert(t.selected && t.needs_request());
    t.attempted(); assert(!t.needs_request() && t.pending());
    t.observe(true,false,1,0); assert(!t.needs_request());
    t.observe(true,true,1,0); assert(!t.pending());
    t.observe(false,false,0,0); assert(t.selected && t.pending() && !t.needs_request());
    t.observe(true,false,1,0); assert(t.needs_request());
    t.attempted(); t.observe(true,true,1,0); assert(!t.pending());
    t.observe(true,false,2,0); assert(t.selected && t.needs_request());
    t.observe(false,false,0,0); t.select(false); assert(!t.selected && !t.needs_request());
    t.observe(true,true,2,0); assert(t.needs_request());
    t.attempted(); t.observe(true,false,2,0); assert(!t.pending());
    PersistentToggle unselected; unselected.observe(true,true,1,0); assert(unselected.selected && !unselected.needs_request());
    unselected.observe(false,false,0,0); assert(unselected.selected && !unselected.needs_request());
    unselected.observe(true,false,2,0); assert(!unselected.selected && !unselected.needs_request());
}
