#include "composition_layout.hpp"
#include <cstdlib>
#include <iostream>
using aurora::composition_layout;
void check(bool value,const char* message){if(!value){std::cerr<<message<<'\n';std::exit(1);}}
int main(){
    check(composition_layout(639,480).w==0,"reject narrow");
    check(composition_layout(1920,359).h==0,"reject short");
    const auto large=composition_layout(1920,1080);
    check(large.x==656&&large.y==160&&large.w==1240&&large.h==760,"1080p fixed size and position");
    const auto small=composition_layout(640,360);
    check(small.x==24&&small.y==24&&small.w==592&&small.h==312,"minimum client");
    for(int w:{640,800,1365,1920,3840})for(int h:{360,720,769,1080,2160}){
        auto r=composition_layout(w,h);
        check(r.x>=24&&r.y>=24&&r.x+r.w==w-24&&r.y+r.h<=h-24,"layout within client");
        check(r.w<=1240&&r.h<=760,"size cap");
    }
    std::cout<<"composition layout checks passed\n";
}
