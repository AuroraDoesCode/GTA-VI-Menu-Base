#include "scripting/script_draw.hpp"
#include <stdexcept>
#include <limits>
#include <iostream>
using namespace aurora;
void check(bool b,const char* t) { if(!b) throw std::runtime_error(t); }
int main() {
    check(draw_bounds(-20,-10,30.2f,40.1f,100,100)==DrawRect{0,0,31,41},"client clipping");
    check(draw_bounds(90,90,120,120,100,100)==DrawRect{90,90,10,10},"right bottom clipping");
    check(draw_bounds(40,40,10,10,100,100)==DrawRect{10,10,30,30},"reverse coords");
    check(draw_bounds(200,200,250,250,100,100).w==0,"outside");
    check(draw_bounds(0,0,std::numeric_limits<float>::infinity(),2,100,100)==DrawRect{},"nonfinite");
    check(merge_draw_bounds({10,10,20,20},{40,40,5,5})==DrawRect{10,10,35,35},"union");
    check(merge_draw_bounds({},{40,40,5,5})==DrawRect{40,40,5,5},"empty");
    std::cout<<"Drawing bounds tests passed\n";
}
