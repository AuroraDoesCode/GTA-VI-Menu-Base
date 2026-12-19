#include "games/gta_vi/catalogues/appearance_reference.hpp"
#include <cassert>
#include <set>
#include <tuple>
using namespace aurora::vi;
int main() {
    namespace ar=appearance_reference;
    assert(std::size(ar::rows)==14819);
    assert(ar::search(ar::Kind::Model,"").size()==2714);
    assert(ar::search(ar::Kind::Outfit,"").size()==357);
    assert(ar::search(ar::Kind::Clothing,"").size()==10263);
    assert(ar::search(ar::Kind::Tattoo,"").size()==1458);
    assert(ar::search(ar::Kind::Morph,"").size()==27);
    std::set<std::tuple<ar::Kind,std::uint64_t,std::uint32_t>> unique;
    for(const auto& r:ar::rows) assert(unique.emplace(r.kind,r.key,r.variation).second);
    appearance::Profile p;
    const auto* model=ar::model(0xb829b6f94cbeb681ULL);
    assert(model && ar::add_to_draft(p,*model) && p.model==0xb829b6f94cbeb681ULL);
    auto hits=ar::search(ar::Kind::Clothing,"Fursuit Suit");
    bool pink=false,purple=false;
    for(auto i:hits) {
        const auto& r=ar::rows[i];
        if(r.key!=0x8175868d)continue;
        assert(ar::add_to_draft(p,r));
        pink|=r.variation==0x9a169951;purple|=r.variation==0xffad6e87;
        const auto prior=p;assert(!ar::add_to_draft(p,r)&&p==prior);
    }
    assert(pink&&purple&&p.items.size()==2);
    auto morphs=ar::search(ar::Kind::Morph,"cleavage");
    assert(morphs.size()==1 && ar::add_to_draft(p,ar::rows[morphs[0]]));
    assert(p.morphs[0].expression==0x046fc973U);
    for(auto i:ar::search(ar::Kind::Clothing,"","F"))assert(ar::rows[i].gender!="M");
    auto invalid=*model;invalid.kind=ar::Kind::Clothing;
    auto prior=p;assert(!ar::add_to_draft(p,invalid)&&p==prior);
}
