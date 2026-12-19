#include "games/gta_vi/features/player/live_wardrobe.hpp"
#include "games/gta_vi/catalogues/appearance_reference.hpp"
#include <cassert>
#include <string_view>
#include <cstdio>
using namespace aurora::vi::wardrobe;
struct Mock {
    int on=0,loaded=0,build_ok=1,request_ok=1,wear_ok=1,builds=0,requests=0,wears=0;
    int worn(Owner,std::uint32_t){return on;}
    int build(Owner,std::uint32_t item,Key& k){++builds;k={item,0xFF0F0001};return build_ok;}
    int resident(Key){return loaded;}
    int request(Key){++requests;return request_ok;}
    int wear(Owner,Key){++wears;return wear_ok;}
};
int main(){
    Owner owner{1,2,3};Controller c;Mock a;
    assert(!c.submit({0},owner,0));assert(c.submit({42},owner,100));assert(!c.submit({43},owner,100));
    c.tick(a,owner,100,true);assert(a.builds==1&&a.requests==1&&a.wears==0);
    c.tick(a,owner,500,true);assert(a.requests==1);
    c.tick(a,owner,1100,true);assert(a.requests==2);
    a.loaded=1;c.tick(a,owner,1200,true);assert(a.wears==1&&c.status(true).busy);
    c.tick(a,owner,1500,true);assert(c.status(true).busy&&a.wears==1);
    a.on=1;c.tick(a,owner,1750,true);assert(!c.status(true).busy&&std::string_view(c.status(true).message).starts_with("Confirmed"));
    assert(c.status(true).confirmed&&c.status(true).completion==1);
    a={};assert(c.submit({42},owner,2000));c.tick(a,{1,2,4},2100,true);assert(!c.status(true).busy&&a.builds==0);
    assert(!c.status(true).confirmed&&c.status(true).completion==2);
    assert(c.submit({42},owner,3000));c.tick(a,owner,3100,false);assert(!c.status(true).busy&&a.builds==0);
    assert(c.submit({42},owner,4000));c.tick(a,owner,4000,true);c.tick(a,owner,14001,true);assert(!c.status(true).busy&&a.wears==0);
    a={};a.request_ok=0;assert(c.submit({42},owner,15000));c.tick(a,owner,15000,true);assert(!c.status(true).busy&&a.wears==0);
    a={};a.on=1;assert(c.submit({42},owner,16000));c.tick(a,owner,16000,true);assert(a.builds==0&&a.wears==0&&!c.status(true).busy);
    a={};a.loaded=1;a.wear_ok=0;assert(c.submit({42},owner,17000));c.tick(a,owner,17000,true);assert(a.wears==1&&!c.status(true).busy);
    a={};a.loaded=1;assert(c.submit({42},owner,18000));c.tick(a,owner,18000,true);c.tick(a,owner,28001,true);assert(!c.status(true).busy&&std::string_view(c.status(true).message).find("not confirmed")!=std::string_view::npos);
    namespace ar=aurora::vi::appearance_reference;size_t n=0;
    for(const auto& r:ar::rows)if(ar::live_clothing(r)){++n;assert(r.kind==ar::Kind::Clothing&&r.variation==0&&ar::live_clothing(static_cast<std::uint32_t>(r.key)));}
    assert(n>8000);std::printf("Eligible default-pack catalogue rows: %zu\n",n);
}
