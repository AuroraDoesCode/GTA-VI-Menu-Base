#include "games/gta_vi/features/vehicle/tuning.hpp"
#include "games/gta_vi/features/vehicle/neon_follow.hpp"
#include "games/gta_vi/natives/vehicle_actions.hpp"
#include "ui/persistent_toggle.hpp"
#include <cstdlib>
#include <iostream>
#include <map>
using namespace aurora;
using namespace vehicle_tuning;
#define CHECK(v) do{if(!(v)){std::cerr<<"FAIL "<<__LINE__<<": " #v "\n";std::abort();}}while(false)
constexpr Target car{1,2,3,4,5}, next{1,2,6,7,5}, other{8,9,3,4,5};
constexpr std::uint32_t engine=0x1324C9DA,paint=0xFDB508CB,spoiler=0xAABBCCDD;
constexpr std::uint32_t stage1=0x1D07C02C,stage3=0x04BF7D0E;
constexpr std::uint32_t old=0x101,red=0x102,blue=0x103,wrong=0x104;
struct Port {
    Target target=car;
    std::map<std::uint32_t,std::uint32_t> fitted{{paint,old},{engine,stage1},{spoiler,0x401}};
    bool readable=true,refuse=false;std::uint32_t refuse_item=0;unsigned writes=0;
    Slots slots(Target t){CHECK(t==target);Slots s{};s.known=true;s.count=3;s.values[0]=engine;s.values[1]=paint;s.values[2]=spoiler;return s;}
    Parts parts(Target t,std::uint32_t slot){CHECK(t==target);Parts p{};p.known=true;
        if(slot==paint){p.values[0]=red;p.values[1]=blue;p.count=2;}
        else if(slot==engine){p.values[0]=stage1;p.values[1]=stage3;p.count=2;}
        return p;
    }
    std::optional<std::uint32_t> read(Target t,std::uint32_t slot){CHECK(t==target);if(!readable)return {};return fitted[slot];}
    std::optional<std::uint32_t> rgb(std::uint32_t i){if(i==red)return 0xff0000;if(i==blue)return 0x0000ff;return {};}
    bool remove(Target t,std::uint32_t item){CHECK(t==target);++writes;for(auto& [s,i]:fitted)if(i==item)i=0;return true;}
    bool fit(Target t,std::uint32_t item){CHECK(t==target);++writes;
        if(refuse||item==refuse_item)return false;
        if(item==stage1||item==stage3)fitted[engine]=item;
        else if(item==old||item==red||item==blue)fitted[paint]=item;
        else return false;
        return true;
    }
};
native::Error abi_test(void*,native::Hash h,native::Context& c) noexcept {
    if(h==native::vehicle_optional_action_anchors[native::VFitVehiclePart].hash){
        CHECK(c.slots==4&&c.args[0]==car.low&&c.args[1]==car.high&&c.args[2]==red&&c.args[3]==0);
        return native::Error::ok;
    }
    CHECK(h==native::vehicle_optional_action_anchors[native::VVehiclePaintRgb].hash);
    CHECK(c.slots==4&&c.args[0]==blue);
    *reinterpret_cast<int*>(c.args[1])=17;*reinterpret_cast<int*>(c.args[2])=34;*reinterpret_cast<int*>(c.args[3])=51;
    *reinterpret_cast<std::uint64_t*>(c.result)=1;
    return native::Error::ok;
}
int main(){
    native::Invoker inv(abi_test,nullptr,4);
    CHECK(native::fit_vehicle_part(inv,{car.low,car.high},red));
    CHECK(native::purchasable_paint_rgb(inv,blue)==0x112233);
    using vi::tuning::Controller;
    Controller c;Port p;c.bind(car);CHECK(c.inspect(p));CHECK(c.select(p,paint));
    CHECK(c.view().current_known&&c.view().item==old);
    CHECK(!c.fit(p,paint,wrong,0)&&p.writes==0);
    p.readable=false;CHECK(!c.fit(p,paint,red,0)&&p.writes==0);p.readable=true;
    CHECK(c.fit(p,paint,red,0)&&p.writes==2&&c.view().busy);
    c.tick(p,499);CHECK(c.view().busy);
    c.tick(p,500);CHECK(!c.view().busy&&c.view().item==red&&c.view().original==old);
    CHECK(c.restore(p,paint,600));c.tick(p,1100);CHECK(p.fitted[paint]==old&&!c.view().busy);
    CHECK(c.paint(p,paint,0x0200ed));c.tick(p,1200);CHECK(c.view().busy);
    c.tick(p,1700);CHECK(c.view().item==blue&&p.fitted[paint]==blue);
    p.refuse_item=red;CHECK(c.fit(p,paint,red,1800));for(int t:{2300,2800,3300,3800})c.tick(p,t);
    CHECK(!c.view().busy&&p.fitted[paint]==blue&&c.view().original==old);p.refuse_item=0;
    CHECK(c.batch(p,false));for(int t=4000;t<6500;t+=500)c.tick(p,t);
    CHECK(!c.view().busy&&p.fitted[engine]==stage3&&p.fitted[paint]==blue&&p.fitted[spoiler]==0x401);
    CHECK(c.batch(p,true));for(int t=6500;t<10500;t+=500)c.tick(p,t);
    CHECK(!c.view().busy&&p.fitted[engine]==stage1&&p.fitted[paint]==old);
    CHECK(c.select(p,paint)&&c.fit(p,paint,red,11000));const auto writes=p.writes;
    c.bind(next);p.target=next;c.tick(p,12000);CHECK(p.writes==writes&&!c.view().busy);
    CHECK(c.inspect(p)&&c.select(p,paint)&&!c.view().original_known);
    CHECK(!c.restore(p,paint,12000));
    p.target=car;c.bind(car);CHECK(c.inspect(p)&&c.select(p,paint)&&c.view().original==old);

    c.bind(other);CHECK(!c.view().slots.known&&!c.view().original_known);
    CHECK(native::valid_vehicle_action({VehicleKind::TuningFit,false,0,selection(engine,stage3)}));
    CHECK(!native::valid_vehicle_action({VehicleKind::TuningFit,false,0,selection(engine,0)}));
    CHECK(native::valid_vehicle_action({VehicleKind::TuningPaint,false,0,selection(paint,0)}));
    CHECK(!native::valid_vehicle_action({VehicleKind::TuningPaint,false,0,selection(paint,0x1000000)}));
    vi_neon::Follow f;
    CHECK(!f.due(car,0,true));
    f.remember(car,vi_neon::pack(15,{128,2,255}),true);
    CHECK(!f.due(car,100,true));
    CHECK(!f.due(next,200,true)&&!f.due(next,499,true)&&f.due(next,500,true));
    CHECK(!f.due(next,5000,true));
    CHECK(!f.due({},5100,true)&&!f.due(car,5200,true)&&f.due(car,5500,true));
    CHECK(!f.due(other,6000,true)&&!f.valid);
    f.remember(car,vi_neon::pack(0,{0,0,0}),true);CHECK(!f.valid);
    Target scope=car;ui::PersistentToggle repair,protect,fuel;
    for(auto* toggle:{&repair,&protect,&fuel}){toggle->observe(true,false,car.low,car.high);toggle->select(true);CHECK(toggle->needs_request());toggle->attempted();}
    CHECK(!ui::change_vehicle_scope(scope,car,repair,protect,fuel)&&repair.selected);
    CHECK(ui::change_vehicle_scope(scope,next,repair,protect,fuel));
    for(auto* toggle:{&repair,&protect,&fuel}){toggle->observe(true,false,next.low,next.high);CHECK(!toggle->selected&&!toggle->needs_request());}
    std::cout<<"Vehicle tuning: live membership, readback, rollback, stock, rank-only upgrade, nearest paint and neon carry passed\n";
}
