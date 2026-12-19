#include "games/gta_vi/natives/vehicle_actions.hpp"
#include "games/gta_vi/natives/black_hole.hpp"
#include "games/gta_vi/natives/custom_underglow.hpp"
#include <cassert>
#include <cstring>
#include <iostream>
namespace cu=aurora::vi_custom_underglow;
namespace n=aurora::native;
struct Mock { unsigned offsets=0,lights=0,dims=0; bool fail_draw=false,fail_pos=false,invalid_dims=false, rotated=false, distorted=false; n::Vec3 first{}; };
static n::Error invoke(void* state,n::Hash h,n::Context& c) noexcept {
    auto& m=*static_cast<Mock*>(state);assert(c.tail==4);
    if(h==cu::dimensions_hash){assert(c.slots==3);assert(c.args[0]==0x1234567887654321ULL);++m.dims;
        if(!m.invalid_dims){auto* mn=reinterpret_cast<float*>(c.args[1]);auto* mx=reinterpret_cast<float*>(c.args[2]);mn[0]=-1;mn[1]=-2;mn[2]=-.8f;mx[0]=1;mx[1]=2;mx[2]=1;}
        return n::Error::ok;}
    if(h==cu::offset_hash){assert(c.slots==4&&c.args[0]==3&&c.args[1]==4);++m.offsets;
        if(m.fail_pos)return n::Error::backend_fault;n::Vec3 p{};std::memcpy(&p,c.args+2,sizeof p);if(m.rotated){const float x=p.x;p.x=-p.y;p.y=x;}if(m.distorted)p.x*=2; p.x+=100;p.y+=200;p.z+=30;std::memcpy(c.result,&p,sizeof p);return n::Error::ok;}
    if(h==cu::light_hash){assert(c.slots==7);if(m.fail_draw)return n::Error::backend_fault;n::Vec3 p{};std::memcpy(&p,c.args,sizeof p);if(!m.lights)m.first=p;assert(c.args[2]<=255&&c.args[3]<=255&&c.args[4]<=255);float radius{},intensity{};std::memcpy(&radius,c.args+5,4);std::memcpy(&intensity,c.args+6,4);assert(radius>=.25f&&radius<=30.f&&intensity>0&&intensity<=1000.f);++m.lights;return n::Error::ok;}
    return n::Error::unknown_hash;
}
int main(){
    static_assert(cu::light_hash==aurora::vi_black_hole::h::light);
    cu::Settings s; assert(cu::valid(s));assert(s.density==aurora::custom_underglow::Density::Smooth);
    using aurora::custom_underglow::Density;
    assert(aurora::custom_underglow::light_count(Density::Smooth,15)==28);
    assert(aurora::custom_underglow::light_count(Density::Dense,15)==40);
    s.density=Density::Sparse;auto bad=s;bad.radius=std::numeric_limits<float>::quiet_NaN();assert(!cu::valid(bad));bad=s;bad.mask=0;assert(!cu::valid(bad));
    assert(!cu::footprint({},{}).measured);auto f=cu::footprint({-1,-2,-.8f,0},{1,2,1,0});assert(f.measured);
    auto layout=cu::points(f,s);assert(layout.count==8);auto p=layout.values;assert(p[0].channel==1&&p[3].channel==2&&p[6].channel==4&&p[7].channel==8);assert(p[0].pos.x<0&&p[3].pos.x>0&&p[6].pos.y>0&&p[7].pos.y<0);
    cu::Controller ctl;Mock m;n::Invoker inv(invoke,&m,4);n::Guid ped{1,2},vehicle{3,4};constexpr auto model=0x1234567887654321ULL;
    assert(ctl.start(s,ped,vehicle,model,1000));ctl.tick(inv,ped,vehicle,model,1,1000,true);assert(m.dims==1&&m.offsets==4&&m.lights==8&&ctl.status(true).measured_dimensions);assert(m.first.x>99&&m.first.x<100&&m.first.z>29&&m.first.z<30);assert(ctl.status(true).requested_lights==8);
    ctl.tick(inv,ped,vehicle,model,1,1001,true);assert(m.lights==8&&!ctl.needs_frame(1));
    s.mask=4;assert(ctl.start(s,ped,vehicle,model,1010));ctl.tick(inv,ped,vehicle,model,2,1020,true);assert(m.lights==9&&m.dims==1&&ctl.status(true).lights==1);
    ctl.pause();assert(ctl.status(true).lights==0&&ctl.active());ctl.tick(inv,ped,{5,6},model,3,1030,true);assert(!ctl.active()&&m.lights==9);
    m.invalid_dims=true;assert(ctl.start(s,ped,vehicle,model,1040));ctl.tick(inv,ped,vehicle,model,4,1040,true);assert(!ctl.status(true).measured_dimensions&&m.lights==10);
    m.fail_pos=true;ctl.tick(inv,ped,vehicle,model,5,1050,true);assert(!ctl.active()&&m.lights==10);m.fail_pos=false;
    m.fail_draw=true;assert(ctl.start(s,ped,vehicle,model,1060));ctl.tick(inv,ped,vehicle,model,6,1060,false);assert(!ctl.active());m.fail_draw=false;
    assert(ctl.start(s,ped,vehicle,model,1070));ctl.stop();ctl.tick(inv,ped,vehicle,model,7,1070,true);assert(m.lights==10&&!ctl.active());

    s.mask=15;s.density=Density::Dense;s.radius=30;s.intensity=1000;
    auto dense=cu::points(f,s);assert(dense.count==40);unsigned counts[4]{};
    for(unsigned j=0;j<dense.count;++j){auto a=dense.values[j];unsigned ch=a.channel==1?0:a.channel==2?1:a.channel==4?2:3;++counts[ch];for(unsigned k=0;k<j;++k){auto b=dense.values[k];assert(a.pos.x!=b.pos.x||a.pos.y!=b.pos.y||a.pos.z!=b.pos.z);}}
    assert(counts[0]==13&&counts[1]==13&&counts[2]==7&&counts[3]==7);
    assert(ctl.start(s,ped,vehicle,model,1080));ctl.tick(inv,ped,vehicle,model,8,1080,false);assert(m.lights==50&&ctl.status(true).requested_lights==40&&ctl.status(true).lights==40);
    s.density=Density::Smooth;s.mask=3;assert(ctl.start(s,ped,vehicle,model,1090));ctl.tick(inv,ped,vehicle,model,9,1090,false);assert(m.lights==68&&ctl.status(true).requested_lights==18);
    s.density=static_cast<Density>(99);assert(!cu::valid(s));s.density=Density::Smooth;
    bad=s;bad.radius=30.1f;assert(!cu::valid(bad));bad=s;bad.intensity=1001;assert(!cu::valid(bad));
    s.effect=cu::Effect::Rainbow;assert(cu::colour(s,0)!=cu::colour(s,1));s.effect=cu::Effect::Pulse;assert(cu::intensity(s,.25)>cu::intensity(s,.75));s.effect=cu::Effect::Breathing;assert(cu::intensity(s,.25)>cu::intensity(s,.75));

    aurora::custom_underglow::Cadence cadence;cadence.submitted_frame(100,1000);cadence.submitted_frame(103,1050);
    assert(cadence.submitted==2&&cadence.skipped==2&&cadence.max_gap_ms==50);
    cadence.submitted_frame(104,1066);assert(cadence.skipped==2&&cadence.max_gap_ms==50);
    assert(ctl.status(true).cadence.submitted==2);
    ctl.tick(inv,ped,vehicle,model,9,1091,false);assert(ctl.status(true).cadence.duplicates==1);
    ctl.tick(inv,ped,vehicle,model,12,1150,false);assert(ctl.status(true).cadence.skipped==2&&ctl.status(true).cadence.max_gap_ms==60);

    Mock rotated;rotated.rotated=true;cu::Controller rc;n::Invoker ri(invoke,&rotated,4);
    cu::Settings original;original.density=Density::Sparse;
    assert(rc.start(original,ped,vehicle,model,2000));rc.tick(ri,ped,vehicle,model,1,2000,true);
    const auto local=cu::points(f,original).values[0].pos;
    assert(rotated.offsets==4&&rotated.lights==8);
    assert(std::abs(rotated.first.x-(100-local.y))<.001f&&std::abs(rotated.first.y-(200+local.x))<.001f&&std::abs(rotated.first.z-(30+local.z))<.001f);
    Mock distorted;distorted.distorted=true;cu::Controller dc;n::Invoker di(invoke,&distorted,4);
    assert(dc.start(original,ped,vehicle,model,2000));dc.tick(di,ped,vehicle,model,1,2000,true);
    assert(distorted.offsets==12&&distorted.lights==8);
    assert(std::abs(distorted.first.x-(100+2*local.x))<.001f);
    std::cout<<"Custom underglow tests passed\n";
}
