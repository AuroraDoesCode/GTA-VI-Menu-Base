#include "core/queue_selection.hpp"
#include <array>
#include <cstdlib>
#include <iostream>
void check(bool v,const char* message){if(!v){std::cerr<<message<<'\n';std::exit(1);}}
int main(){
    std::array<int,4> devices{1,2,1,3};
    auto pick=[&](std::size_t count,int device,bool overflow=false){return aurora::choose_queue(count,overflow,[&](std::size_t i){return devices.at(i)==device;});};
    check(pick(0,1).matches==0,"empty");
    check(pick(4,4).matches==0,"no match");
    check(pick(4,2).unique()&&pick(4,2).index==1,"single candidate");
    check(!pick(4,1).unique()&&pick(4,1).matches==2,"ambiguous device");
    check(!pick(4,2,true).unique(),"overflow must refuse");
    check(!pick(0,4,true).unique(),"incomplete observation must refuse");
    int a=0,b=0;
    std::array<const void*,4> queues{&a,&a,&b,nullptr};
    auto same=[&](std::size_t n){return aurora::all_buffers_share_queue(n,[&](std::size_t i){return queues.at(i);});};
    check(same(2),"explicit identical queues");
    check(!same(3),"alternate queue rejected");
    check(!same(0),"empty explicit binding rejected");
    check(!same(17),"invalid buffer count rejected");
    queues[0]=nullptr;check(!same(2),"missing first queue rejected");
    queues[0]=&a;queues[1]=nullptr;check(!same(2),"missing later queue rejected");
    std::cout<<"queue selection: 12 checks passed\n";
}
