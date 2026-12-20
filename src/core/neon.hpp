#pragma once
#include <array>
#include <cmath>
#include <algorithm>
#include <vector>
namespace iv {
enum NeonSide:unsigned { NeonLeft=1,NeonRight=2,NeonFront=4,NeonRear=8 };
enum class NeonLayout:unsigned { Sparse, Smooth, Dense };
inline constexpr float neonMinRange=.1f,neonMaxRange=30.f,neonMaxIntensity=1000.f;
struct NeonSettings {
    std::array<float,3> rgb{.75f,.17f,1.f};
    float range{4.f},intensity{8.f},width{.95f},length{1.65f},height{-.42f},rainbowSpeed{.25f};
    unsigned sides{15};
    bool rainbow{};
    NeonLayout layout{NeonLayout::Smooth};
};
// Only change lighting controls. Preserve the colour, animation and fit.
inline void neonClassic(NeonSettings& n) {
    n.range=2.3f;n.intensity=3.f;n.layout=NeonLayout::Sparse;
}
inline void neonWideGlow(NeonSettings& n) {
    n.range=12.f;n.intensity=350.f;n.layout=NeonLayout::Smooth;
}
struct NeonPoint {float x,y,z;};
inline bool validNeon(const NeonSettings& n) {
    for(float c:n.rgb)if(!std::isfinite(c)||c<0||c>1)return false;
    return std::isfinite(n.range)&&n.range>=neonMinRange&&n.range<=neonMaxRange&&
        std::isfinite(n.intensity)&&n.intensity>=0&&n.intensity<=neonMaxIntensity&&
        std::isfinite(n.width)&&n.width>0&&n.width<=10&&
        std::isfinite(n.length)&&n.length>0&&n.length<=20&&
        std::isfinite(n.height)&&std::abs(n.height)<=5&&
        std::isfinite(n.rainbowSpeed)&&n.rainbowSpeed>=0&&n.rainbowSpeed<=10&&
        (n.sides&15u)!=0&&(n.sides&~15u)==0&&
        static_cast<unsigned>(n.layout)<=static_cast<unsigned>(NeonLayout::Dense);
}
inline std::vector<NeonPoint> neonPoints(const NeonSettings& n) {
    std::vector<NeonPoint> points;
    if(!validNeon(n))return points;
    const int longCount=n.layout==NeonLayout::Sparse?2:n.layout==NeonLayout::Smooth?4:6;
    const int endCount=n.layout==NeonLayout::Sparse?1:n.layout==NeonLayout::Smooth?2:4;
    points.reserve(2*(longCount+endCount));
    // Stay inside the corners so adjacent strips do not stack identical lights.
    auto spacing=[](int i,int count,float extent) {
        return count==1?0.f:extent*(2.f*static_cast<float>(i)/(count-1)-1.f);
    };
    for(float side:{-1.f,1.f})if(n.sides&(side<0?NeonLeft:NeonRight))
        for(int i=0;i<longCount;++i)
            points.push_back({side*n.width,spacing(i,longCount,.68f*n.length),n.height});
    for(float end:{1.f,-1.f})if(n.sides&(end>0?NeonFront:NeonRear))
        for(int i=0;i<endCount;++i)
            points.push_back({spacing(i,endCount,.68f*n.width),end*n.length,n.height});
    return points;
}
inline std::array<int,3> neonColour(const NeonSettings& n,double seconds) {
    if(!validNeon(n))return {0,0,0};
    auto rgb=n.rgb;
    if(n.rainbow) {
        const double f=std::isfinite(seconds)&&n.rainbowSpeed>0?std::fmod(seconds,1.0/n.rainbowSpeed)*n.rainbowSpeed:0;
        const double h=(f<0?f+1:f)*6;
        const int index=static_cast<int>(h)%6;const float x=static_cast<float>(h-std::floor(h));
        const std::array<std::array<float,3>,6> colours{{{1,x,0},{1-x,1,0},{0,1,x},{0,1-x,1},{x,0,1},{1,0,1-x}}};
        rgb=colours[index];
    }
    return {int(std::lround(rgb[0]*255)),int(std::lround(rgb[1]*255)),int(std::lround(rgb[2]*255))};
}
}
