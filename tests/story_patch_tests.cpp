#include "games/gta_v_enhanced/story_patches.hpp"
#include <cstdio>
#include <cstdlib>

using namespace aurora::enhanced;
using script::PatchError;

static void check_at(bool v, int line) { if (!v) { std::fprintf(stderr, "failed at %d\n", line); std::abort(); } }
#define check(v) check_at((v), __LINE__)

int main() {
    // No payload ships until verified by hand.
    check(story_patches::definitions().empty());
    check(story_patches::register_all() == 0);

    script::PatchManager manager;
    story_patches::Registry reg(manager);

    story_patches::Definition d;
    d.name = "t"; d.script_hash = 0x1234; d.signature = "AA BB ? CC"; d.offset = 1;
    d.replacement = {0x11}; d.verified_build = "mock";

    // Incomplete definitions are rejected.
    auto bad = d; bad.verified_build.clear();
    check(reg.add(bad).error == story_patches::Error::InvalidDefinition);
    bad = d; bad.name.clear();  check(!reg.add(bad));
    bad = d; bad.replacement.clear(); check(!reg.add(bad));
    bad = d; bad.signature = "GG"; check(reg.add(bad).error == story_patches::Error::Manager);
    check(reg.size() == 0);

    // Registered disabled; enable/disable round-trip.
    check(reg.add(d) && reg.contains("t") && !reg.enabled("t") && reg.size() == 1);
    check(reg.add(d).error == story_patches::Error::Duplicate);
    check(reg.enable("t") && reg.enabled("t") && manager.has_enabled_patches());
    check(reg.disable("t") && !reg.enabled("t") && !manager.has_enabled_patches());
    check(reg.enable("missing").error == story_patches::Error::NotRegistered);
    check(reg.disable("missing").error == story_patches::Error::NotRegistered);
    std::puts("story patch tests passed");
}
