#include "games/gta_vi/catalogues/character_models.hpp"
#include <cstdlib>
#include <set>
#include <iostream>
using namespace aurora::vi;
void check(bool ok){if(!ok)std::abort();}
int main(){
    check(character::model_key("PLAYER_STORY000_00")==0x6B13B6B43F959856ULL);
    check(character::model_key("banshee")==0x4892BE1F9E76DE37ULL);
    check(character::model_key("prop_am_gurney_01a")==0x69A90EE1885248A2ULL);
    check(character::model_key("a_f_m_aa_corporate_formal_mixed_high_00")==0x05FE32FB3876D61DULL);
    check(character::parse_key("0x6b13b6b43f959856")==0x6B13B6B43F959856ULL);
    check(character::parse_key("0x3F959856")==0);
    check(character::parse_key("0x6b13b6b43f95985z")==0);
    check(character::parse_key("0x0000000000000000")==0);
    check(character::parse_key("0xFFFFFFFFFFFFFFFF")==UINT64_MAX);
    check(character::find(0)==nullptr);
    check(character::find(0x3F959856)==nullptr);
    check(character::find(0x6B13B6B43F959856ULL)->name=="player_story000_00");
    check(character::filter("0x6B13B6B43F959856",{}).size()==1);
    check(character::filter("0x6B13B6B43F959856","Animals").empty());
    check(character::filter("",{}).size()==2497);
    std::set<std::uint64_t> seen;
    std::set<std::string_view> names;
    for(const auto& row:reference::characters){auto key=character::model_key(row.name);check(key && seen.insert(key).second && names.insert(row.name).second);check(character::find(key)==&row);}
    check(std::size(character::metadata_rows)==331);
    for(const auto& row:character::metadata_rows){check(names.contains(row.name));check(character::metadata(row.name)==&row);check(row.record_hash && row.reference_scale>0);}
    check(!character::metadata("not_a_model"));
    check(character::metadata("ag_beuz_f_00")->record_hash==0x9388BA6A);
    std::cout<<"GTA VI full-width model keys, catalogue uniqueness, exact search and metadata tests passed\n";
}
