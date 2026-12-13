#include "core/native_invoker.hpp"
#include "games/gta_vi/natives/resolver.hpp"
#include <cstdlib>
#include <iostream>
#include <utility>
using namespace aurora::native;
void check(bool v,const char* msg){if(!v){std::cerr<<"FAIL: "<<msg<<'\n';std::exit(1);}}
constexpr Hash hash=0x582c0998b0981713ULL;
struct Mock {int calls{};Invoker* invoker{};};
Error fake(void* u,Hash h,Context& c) noexcept {
    auto& m=*static_cast<Mock*>(u);++m.calls;
    if(h==99)return Error::backend_fault;
    if(h==98)return m.invoker->invoke<int>(hash).error==Error::reentrant?Error::ok:Error::backend_fault;
    if(h==100) {
        if(c.slots!=2) return Error::backend_fault;
        double value{}; std::memcpy(&value,c.args,sizeof(value));
        auto* output=reinterpret_cast<std::uint64_t*>(static_cast<std::uintptr_t>(c.args[1]));
        if(value!=12.5 || !output) return Error::backend_fault;
        *output=0xAABBCCDDEEFF0011ULL;
        const double result=6.25; std::memcpy(c.result,&result,sizeof(result));
        return Error::ok;
    }
    if(h!=hash)return Error::unknown_hash;
    if(c.tail!=4)return Error::backend_fault;
    if(c.slots==0){std::uint32_t zero=0;std::memcpy(c.result,&zero,4);return Error::ok;}
    if(c.slots!=4||c.args[0]!=1||c.args[2]!=0x1122334455667788ULL||c.args[3]!=0x99aabbccddeeff00ULL)return Error::backend_fault;
    float f{};std::memcpy(&f,c.args+1,4);if(f!=1.25f||c.args[1]>>32)return Error::backend_fault;
    const Guid g{c.args[2],c.args[3]};std::memcpy(c.result,&g,sizeof(g));return Error::ok;
}
template<std::size_t... I> auto overflow(Invoker& inv,std::index_sequence<I...>){return inv.invoke<void>(hash,static_cast<unsigned>(I)...);}
void stub(std::vector<std::uint8_t>& text,std::size_t off,Hash h,bool near=false){
    const std::uint8_t cmp[]={0x83,0x79,0x10,0};std::memcpy(text.data()+off+3,cmp,4);
    auto p=off+7;
    if(near){text[p]=0x0f;text[p+1]=0x88;std::int32_t rel=32-13;std::memcpy(text.data()+p+2,&rel,4);}
    else {text[p]=0x78;text[p+1]=32-9;}
    text[off+32]=0x49;text[off+33]=0xbb;std::memcpy(text.data()+off+34,&h,8);
}
int main(){
    Mock mock;Invoker inv(fake,&mock,4);mock.invoker=&inv;
    auto zero=inv.invoke<std::uint32_t>(hash);check(zero&&zero.value==0,"valid zero result");
    auto guid=inv.invoke<Guid>(hash,true,1.25f,Guid{0x1122334455667788ULL,0x99aabbccddeeff00ULL});check(guid&&guid.value.low==0x1122334455667788ULL&&guid.value.high==0x99aabbccddeeff00ULL,"two-slot GUID and float");
    std::uint64_t output{}; auto extended=inv.invoke<double>(100,12.5,ptr(&output));
    check(extended&&extended.value==6.25&&output==0xAABBCCDDEEFF0011ULL,"double and explicit native pointer argument");
    auto before=mock.calls;check(overflow(inv,std::make_index_sequence<33>{}).error==Error::argument_overflow&&mock.calls==before,"reject overflow without dispatch");
    check(inv.invoke<void>(1).error==Error::unknown_hash,"unknown native");check(inv.invoke<int>(99).error==Error::backend_fault,"backend fault");check(static_cast<bool>(inv.invoke<void>(98)),"reentrancy blocked");
    Invoker disabled(nullptr,nullptr,0);check(disabled.invoke<int>(hash).error==Error::disabled,"disabled");
    Frame frame(0);for(int i=0;i<31;++i)check(frame.push(i),"fill slots");check(!frame.push(Guid{})&&!frame.valid(),"reject partial GUID overflow");
    Queue queue;Error wrong=Error::ok;std::size_t wrong_drain=100;bool submitted=false;int executed=0;
    std::thread producer([&]{wrong=inv.invoke<int>(hash).error;submitted=queue.submit([&](Invoker& i){check(static_cast<bool>(i.invoke<int>(hash)),"queued call");++executed;});wrong_drain=queue.drain(inv);});producer.join();
    check(wrong==Error::wrong_thread&&wrong_drain==0&&submitted,"thread gate");check(queue.drain(inv)==1&&executed==1,"queued completion");
    for(int i=0;i<64;++i){check(queue.submit([](Invoker&){}),"queue capacity");}check(!queue.submit([](Invoker&){}),"queue limit");check(queue.drain(inv)==4,"tick budget");
    std::vector<std::uint8_t> text(512,0x90);stub(text,0,hash);stub(text,64,hash,true);stub(text,128,0x1234,true);stub(text,192,0x5678);text[200]=0x80;
    constexpr std::uint32_t base=0x1000;std::vector<FunctionRange> ranges{{base,base+64},{base+64,base+128},{base+128,base+192},{base+128,base+192},{base+192,base+256},{0,base+1},{base+500,base+999}};
    auto d=discover(text,base,ranges);check(d.ambiguous.contains(hash)&&!d.find(hash),"duplicate identifier refused");check(d.find(0x1234)==base+128,"near branch and duplicate same address");

    std::vector<std::uint8_t> bad(64,0x90);stub(bad,0,0x42);bad[8]=0x80;check(!candidate(bad,0,bad.size()),"invalid branch");check(!candidate(bad,0,5),"truncated range");
    check(candidate(text,0,64)==hash,"short branch");check(candidate(text,64,128)==hash,"near branch");
    std::cout<<"Native tests passed: ABI layout, slot packing, double and explicit pointer arguments, zero result, overflow, backend errors, thread ownership, reentrancy, queue bounds, short/near branch discovery, ambiguity and malformed ranges\n";
}
