#include "games/gta_vi/catalogues/ped_catalogue.hpp"
#include "games/gta_vi/catalogues/asset_catalogue.hpp"
#include <cassert>
#include <fstream>
#include <iostream>
#include <set>
#include <sstream>
namespace pc=aurora::vi::ped_catalogue;
namespace ar=aurora::vi::appearance_reference;
namespace ac=aurora::vi::asset_catalogue;
namespace cs=aurora::vi::catalogue_search;
int main(int argc,char** argv){
    assert(cs::matches("  police\tFEMALE  ",{"Police Officer","Female"}));
    assert(!cs::matches("police unknown",{"Police Officer","Female"}));
    assert(cs::matches(" \t",{}));
    assert(std::string_view(cs::hex_key(0x8000000000000001ULL).data())=="0x8000000000000001");
    assert(std::string_view(cs::hex_key(1,false).data())=="0x00000001");
    std::set<std::uint64_t> keys;
    std::size_t both=0,named=0,legacy=0,mismatches=0;
    for(const auto& r:pc::rows()){
        assert(keys.insert(r.key).second && r.key && !r.name().empty());
        assert(pc::find(r.key)==&r);
        both+=r.named&&r.legacy;named+=r.named!=nullptr;legacy+=r.legacy!=nullptr;mismatches+=r.name_key_mismatch();
        if(r.named)assert(r.key==r.named->key);
        if(r.legacy)assert(r.key==aurora::vi::character::model_key(r.legacy->name));
    }
    assert(named==2714 && legacy==2497 && pc::rows().size()==named+legacy-both);
    assert(pc::find(0xb829b6f94cbeb681ULL)->name()=="Activity NPC (M) #2");
    assert(pc::search("0xB829B6F94CBEB681").size()==1);
    assert(pc::search("corporate formal").size()>0);
    assert(pc::search("", "animal").size()>0);
    for(const auto& row:pc::rows()) if(row.legacy){
        const auto key=cs::hex_key(row.key);
        assert(pc::search(key.data(),row.legacy->category).size()==1);
    }
    assert(pc::search("__missing__").empty());
    assert(pc::search("").size()==pc::rows().size());
    auto matches=ar::search(ar::Kind::Clothing,"0x8175868D 0x9A169951");
    assert(matches.size()==1&&ar::rows[matches[0]].variation==0x9a169951U);
    assert(ar::search(ar::Kind::Model,"0xB829B6F94CBEB681").size()==1);
    ac::Catalogue assets;
    std::istringstream good("Drawable | Some Object\r\nFragment | Some Other Object\n");
    assert(assets.load(good,false));
    assert(assets.rows[0].name()=="Some Object");
    assert(assets.search("some object").size()==2);
    assert(assets.search("object","Fragment").size()==1);
    std::istringstream malformed("Drawable | Fine\ninvalid\n");
    assert(!assets.load(malformed,false)&&assets.rows.size()==2);
    std::istringstream dict("ambient@abc@def\nambient@def\nother@abc\n");
    assert(assets.load(dict,true)&&assets.categories.size()==2);
    assert(assets.rows[0].name()=="ambient@abc@def"&&assets.search("abc","ambient").size()==1);
    assert(argc==2);
    for(auto [file,count]: {std::pair{"objects.txt",210647}, {"animation_dicts.txt",70119},{"items.txt",241},{"missions.txt",145},{"vehicle_parts.txt",27400}}){
        std::ifstream input(std::string(argv[1])+"/"+file);
        assert(assets.load(input,std::string_view(file)=="animation_dicts.txt"));
        assert(assets.rows.size()==static_cast<std::size_t>(count));
        assert(assets.search("").size()==assets.rows.size());
        assert(!assets.categories.empty());
    }
    std::cout<<"Merged models: "<<keys.size()<<"; overlapping keys: "<<both<<"; named-only: "<<named-both<<"; older-only: "<<legacy-both<<"; name/key mismatches: "<<mismatches<<"\n";
}
