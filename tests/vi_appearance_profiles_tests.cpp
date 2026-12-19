#include "games/gta_vi/features/player/appearance_profiles.hpp"
#include <cassert>
#include <limits>
using namespace aurora::vi::appearance;
int main() {
    Profile p;
    p.model=0xFEDCBA9876543210ull;p.donor=0x8000000000000001ull;
    p.seed=123;p.outfit=0xFFFFFFFFu;p.primary_hair=42;p.secondary_hair=43;
    p.metaped_type=2;p.height_cm=170;p.fat=-.4f;p.muscle=.3f;p.scale=1.1f;
    p.items={{0xFFFFFFFFu,0},{1,2},{1,3}};p.morphs={{2,-1.25f},{0xFFFFFFFFu,2.5f}};
    assert(valid(p));Library l;assert(l.put("Local","Example profile",p));
    std::ostringstream out;assert(l.save(out));std::istringstream in(out.str());Library r;
    assert(r.load(in));assert(r.find("local","example profile")->value==p);
    auto bad=p;bad.items.push_back(bad.items.front());assert(!valid(bad));
    bad=p;bad.morphs.push_back(bad.morphs.front());assert(!valid(bad));
    bad=p;bad.scale=std::numeric_limits<float>::infinity();assert(!valid(bad));
    bad=p;bad.height_cm=119;assert(!valid(bad));
    bad=p;bad.metaped_type=256;assert(!valid(bad));
    bad=p;bad.items.resize(129);assert(!valid(bad));
    assert(valid(Profile{}));
    std::istringstream invalid("AURORA_PRESET VI_METAPED 1\n\"Local\" \"Bad\" -1 0 0 0 0 0 255 0 0 0 1 0 0\n");
    assert(!r.load(invalid));assert(r.find("Local","Example profile")->value==p);
    std::istringstream imported("AURORA_PRESET VI_METAPED 1\n\"Local\" \"Imported\" 18364758544493064720 9223372036854775809 123 4294967295 42 43 2 170 -0.4 0.3 1.1 3 4294967295 0 1 2 1 3 2 2 -1.25 4294967295 2.5\n");
    assert(r.load(imported));assert(r.find("Local","Imported")->value==p);
    if (const auto path=std::filesystem::temp_directory_path()/"aurora_vi_appearance_test.cfg"; true) {
        std::error_code ec;std::filesystem::remove(path,ec);assert(save(path,r));Library from_disk;assert(load(path,from_disk));assert(from_disk.find("Local","Imported")->value==p);
        assert(from_disk.put("Local","Another",Profile{}));assert(save(path,from_disk));assert(load(path,r));assert(r.size()==2);std::filesystem::remove(path,ec);
    }
}
