#include "games/gta_vi/features/vehicle/neon.hpp"
#include "games/gta_vi/natives/vehicle_actions.hpp"
#include <cassert>
#include <iostream>
#include <string>
namespace neon=aurora::vi_neon;
int main(){
    using namespace aurora;
    const neon::Rgb purple{165,51,230};
    for(unsigned m=0;m<16;++m){
        assert(neon::mask(neon::channels(m))==m);
        const auto packed=neon::pack(m,purple);
        assert(neon::valid(packed)&&neon::colour(packed)==purple&&packed>>24==m);
        assert(native::valid_vehicle_action({VehicleKind::NeonApply,false,0.f,packed}));
    }
    assert(!neon::valid(0x10000000ULL));
    assert(!native::valid_vehicle_action({VehicleKind::NeonApply,false,0.f,0x10000000ULL}));
    assert(neon::read_mask({1,0,1,0})==5);
    assert(neon::read_mask({0,0,0,0})==0);
    assert(!neon::read_mask({0,0,2,0}));
    neon::LightingBuffer buffer{};buffer.bytes.fill(0x5a);const auto before=buffer;
    neon::edit_channels(buffer,neon::channels(5));
    for(unsigned i=0;i<48;++i)assert(buffer.bytes[i]==(i>=8&&i<12?std::uint8_t((5>>(i-8))&1):before.bytes[i]));

    neon::LightingBuffer off{};off.bytes[4]=0x7a;
    neon::edit_channels(off,neon::channels(15),true);
    assert(off.bytes[0]==1 && off.bytes[4]==0x7a);
    assert(off.bytes[8]==1 && off.bytes[11]==1);
    neon::edit_channels(off,neon::channels(0),true);
    assert(off.bytes[0]==1 && off.bytes[8]==0 && off.bytes[11]==0);
    off.bytes[0]=2;neon::edit_channels(off,neon::channels(5),true);assert(off.bytes[0]==2);
    off.bytes[0]=0;neon::edit_channels(off,neon::channels(5),false);assert(off.bytes[0]==0);
    neon::edit_channels(off,neon::channels(0),true);assert(off.bytes[0]==0);
    std::string order;
    bool flags_ok=true,channels_ok=true,rgb_ok=true,lights_ok=true;
    std::optional<std::uint8_t> live=5;
    std::optional<bool> unsuppression=true;
    static_assert(native::vehicle_optional_action_anchors[native::VSuppressNeons].hash==0x2D3301DFFC5A2B99ULL);
    auto run=[&](unsigned m,bool light){
        order.clear();
        return neon::apply(neon::pack(m,purple),light,
            [&](const auto& c){assert(neon::mask(c)==m);order+='F';return flags_ok;},
            [&](const auto& c){assert(neon::mask(c)==m);order+='C';return channels_ok;},
            [&](auto colour){assert(colour==purple);order+='R';return rgb_ok;},
            [&]{order+='L';return lights_ok;},[&]{order+='U';return unsuppression;},[&]{order+='V';return live;});
    };
    auto r=run(5,false);assert(order=="FCRUV"&&r.unsuppressed==true&&neon::complete(r,5,false)&&neon::confirmed(r,5));
    r=run(5,true);assert(order=="FCRLUV"&&r.unsuppressed==true&&neon::complete(r,5,true)&&neon::confirmed(r,5));
    live=0;r=run(0,true);assert(order=="FCV"&&!r.unsuppressed.has_value()&&neon::complete(r,0,true)&&neon::confirmed(r,0));
    live=5;unsuppression=std::nullopt;r=run(5,true);assert(order=="FCRLUV"&&!r.unsuppressed.has_value()&&neon::complete(r,5,true));
    unsuppression=false;r=run(5,true);assert(r.unsuppressed==false&&neon::complete(r,5,true));unsuppression=true;
    live=std::nullopt;r=run(5,false);assert(neon::complete(r,5,false)&&!neon::confirmed(r,5));
    live=7;r=run(5,false);assert(!neon::confirmed(r,5));
    flags_ok=false;r=run(5,true);assert(order=="FV"&&!neon::complete(r,5,true));flags_ok=true;
    channels_ok=false;r=run(5,true);assert(order=="FCV"&&!neon::complete(r,5,true));channels_ok=true;
    rgb_ok=false;r=run(5,true);assert(order=="FCRV"&&!neon::complete(r,5,true));rgb_ok=true;
    lights_ok=false;r=run(5,true);assert(order=="FCRLV"&&!neon::complete(r,5,true));
    std::cout<<"Underglow sequence, packed request, readback and partial-failure checks passed\n";
}
