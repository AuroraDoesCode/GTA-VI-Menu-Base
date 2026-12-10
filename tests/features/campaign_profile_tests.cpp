#include "games/gta_v_common/features/features.hpp"
#include <iostream>
#include <stdexcept>
using namespace aurora::gta_v_common::features;
int checks=0;
void check(bool ok){++checks;if(!ok)throw std::runtime_error("check "+std::to_string(checks));}
template<class C,class V> void exercise(C& catalog,V a,V b,V invalid,const std::string& badrow){
    check(catalog.size()==0);check(catalog.put("Campaign","A",a));check(catalog.put("Campaign","B",b));
    check(!catalog.put("Campaign","Invalid",invalid));check(catalog.size()==2);
    check(catalog.find("campaign","a")->value==a);check(catalog.find("campaign","b")->value==b);
    check(!catalog.rename("Campaign","A","Campaign","B"));check(catalog.rename("Campaign","A","Archive","First"));
    std::stringstream data;check(catalog.save(data));C copy;check(copy.load(data));check(copy.list()==catalog.list());
    const auto snapshot=copy.list();std::stringstream save;check(copy.save(save));
    std::stringstream malformed(save.str()+badrow+"\n");check(!copy.load(malformed));check(copy.list()==snapshot);
    std::stringstream trailing(save.str()+"garbage\n");check(!copy.load(trailing));check(copy.list()==snapshot);
    check(copy.erase("Archive","First"));check(!copy.find("Archive","First"));check(copy.size()==1);
}
int main(){
    PresetLibrary p;
    player::CampaignProfile a,b,bad; b.god_mode=true;b.no_ragdoll=true;b.health_percent=70;bad.health_percent=101;
    check(!a.god_mode&&!a.invisible&&!a.no_ragdoll);check(a.health_percent==100);
    exercise(p.campaign_players,a,b,bad,"\"Campaign\" \"Bad\" 2 0 0 0 0 0 100");
    for(int hp=-2;hp<=102;++hp){a.health_percent=hp;check(player::CampaignCodec::valid(a)==(hp>=1&&hp<=100));}
    using Preference=player::WantedProfile::Preference;
    player::WantedProfile w{},fixed{Preference::Fixed,5},invalid{Preference::None,3};
    exercise(p.wanted,w,fixed,invalid,"\"Campaign\" \"Bad\" 3 0");
    for(int stars=-1;stars<=6;++stars){check(player::WantedCodec::valid({Preference::Fixed,stars})==(stars>=0&&stars<=5));check(player::WantedCodec::valid({Preference::None,stars})==(stars==0));}
    check(!player::WantedCodec::valid({static_cast<Preference>(7),0}));
    weapons::LoadoutProfile l,m,k;m.description="Test loadout";m.infinite_ammo=true;m.damage_percent=200;k.melee_percent=1001;
    check(!l.infinite_ammo&&!l.infinite_clip&&!l.refill_ammo);check(l.damage_percent==100&&l.melee_percent==100);
    exercise(p.loadouts,l,m,k,"\"Campaign\" \"Bad\" \"Plan\" 0 3 0 100 100");
    for(int v:{-1,0,1,100,1000,1001}){l.damage_percent=v;check(weapons::LoadoutCodec::valid(l)==(v>=0&&v<=1000));}
    std::cout<<checks<<" campaign profile checks passed\n";
}
