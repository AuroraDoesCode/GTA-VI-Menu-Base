#pragma once
#include <algorithm>
namespace iv::aurora {
struct DashboardLayout {
    float x{},y{},w{},h{},rail{},left{},right{},contentTop{},footer{};
    bool expanded{};
};
inline DashboardLayout dashboardLayout(float sw,float sh,float scale=1.f) {
    const float margin=std::min(24.f,std::max(0.f,std::min(sw,sh)*.03f));
    DashboardLayout l{};
    l.w=std::max(1.f,std::min(1240.f,sw-2*margin));
    l.h=std::max(1.f,std::min(760.f,sh-2*margin));
    l.x=std::max(0.f,sw-l.w-margin); l.y=std::max(0.f,(sh-l.h)*.5f);
    l.expanded=l.w>=1000.f && scale<=1.25f;
    l.rail=l.expanded?182.f:std::clamp(l.w*.14f,52.f,86.f);
    l.left=l.rail+24.f; l.right=l.w-16.f;
    l.contentTop=std::max(114.f,92.f+20.f*scale);
    l.footer=l.h-std::max(48.f,28.f+20.f*scale);
    return l;
}
}
