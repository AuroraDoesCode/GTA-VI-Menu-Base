#include "ui/wheel_input.hpp"
#include <cstdlib>
#include <iostream>
using namespace aurora;
void check(bool result,const char* name){if(!result){std::cerr<<name<<'\n';std::exit(1);}}
int main(){
    WheelInput w;w.add(120,false);w.add(30,false);w.add(-60,true);
    auto d=w.take();check(d.y==1.25f&&d.x==.5f,"vertical and inverted horizontal partial detents");
    d=w.take();check(d.x==0&&d.y==0,"consume once");
    w.add(-240,false);d=w.take();check(d.y==-2,"negative scroll");
    w.add(120,false);w.clear();check(w.take().y==0,"hide clears pending events");
    w.add(30000,false);w.add(12000,false);check(w.take().y==100,"bounded accumulator");
    check(wheel_inside(-10,20,-10,20,40,80),"inclusive origin; negative monitor coordinates");
    check(!wheel_inside(40,50,-10,20,40,80),"exclusive right edge");
    check(!wheel_inside(0,80,-10,20,40,80),"exclusive bottom edge");
    std::cout<<"wheel input checks passed\n";
}
