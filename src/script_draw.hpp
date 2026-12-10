#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>
#include <utility>
namespace aurora {
struct DrawColor { unsigned char r{},g{},b{},a{255}; };
struct DrawRect { int x{},y{},w{},h{}; bool operator==(const DrawRect&) const = default; };
// Coordinates are client-local. A bounded rectangle is sufficient for composition clipping.
inline DrawRect draw_bounds(float x1,float y1,float x2,float y2,int width,int height) noexcept {
    if(width<=0||height<=0||!std::isfinite(x1)||!std::isfinite(y1)||!std::isfinite(x2)||!std::isfinite(y2)) return {};
    const auto cx=[&](float x){return std::clamp(x,0.f,static_cast<float>(width));};
    const auto cy=[&](float y){return std::clamp(y,0.f,static_cast<float>(height));};
    int l=static_cast<int>(std::floor(cx(std::min(x1,x2)))), t=static_cast<int>(std::floor(cy(std::min(y1,y2))));
    int r=static_cast<int>(std::ceil(cx(std::max(x1,x2)))), b=static_cast<int>(std::ceil(cy(std::max(y1,y2))));
    return {l,t,r-l,b-t};
}
inline DrawRect merge_draw_bounds(DrawRect a,DrawRect b) noexcept {
    if(a.w<=0||a.h<=0) return b;
    if(b.w<=0||b.h<=0) return a;
    int x=std::min(a.x,b.x),y=std::min(a.y,b.y);
    return {x,y,std::max(a.x+a.w,b.x+b.w)-x,std::max(a.y+a.h,b.y+b.h)-y};
}
class DrawPort {
public:
    virtual ~DrawPort()=default;
    virtual void rect(float x,float y,float w,float h,DrawColor c,float rounding,float thickness,bool filled)=0;
    virtual void gradient(float x,float y,float w,float h,DrawColor tl,DrawColor tr,DrawColor br,DrawColor bl)=0;
    virtual void line(float x,float y,float x2,float y2,DrawColor c,float thickness)=0;
    virtual void circle(float x,float y,float radius,DrawColor c,float thickness,bool filled)=0;
    virtual void triangle(float x,float y,float x2,float y2,float x3,float y3,DrawColor c,float thickness,bool filled)=0;
    virtual void text(float x,float y,const char* text,DrawColor c,float size)=0;
    virtual bool image(const char* path,float x,float y,float w,float h,DrawColor c)=0;
    virtual std::pair<float,float> screen_size() const=0;
    virtual std::pair<float,float> text_size(const char* text,float size) const=0;
};
}
