#include "platform/backbuffer_evidence.hpp"
#include <cstdlib>
#include <iostream>
using aurora::BackbufferEvidence;using aurora::BufferActivity;
void check(bool v,const char* label){if(!v){std::cerr<<label<<'\n';std::exit(1);}}
BufferActivity complete(unsigned i){auto bit=1u<<i;return {bit,bit,bit,bit,0};}
int main(){
 BackbufferEvidence e;check(!e.present(0,2),"empty");
 for(unsigned i=0;i<11;++i){e.submit(11,complete(i%2));check(!e.present(i%2,2),"minimum frames");}
 e.submit(11,complete(1));check(e.present(1,2)==11,"consistent evidence");
 check(!e.present(0,2)&&e.streak==0,"missing frame resets");
 e={};for(unsigned i=0;i<20;++i){e.submit(11,complete(0));check(!e.present(0,2),"must cover all buffers");}
 e={};e.submit(11,{1,1,1,0,0});check(!e.present(0,1),"missing exit");
 e.submit(11,{1,0,0,1,0});check(!e.present(0,1),"no cross-frame merge");
 e={};e.submit(11,{1,1,1,0,0});e.submit(11,{1,0,0,1,0});e.present(0,1);check(e.streak==1,"same queue separate lists");
 e={};e.submit(11,{1,1,1,0,0});e.submit(22,{1,0,0,1,0});check(!e.present(0,1)&&e.conflict,"cross queue conflict");
 e.submit(11,complete(0));check(!e.present(0,1),"conflict stays blocked");
 e={};e.submit(11,complete(0));e.present(0,1);e.submit(22,complete(0));check(!e.present(0,1)&&e.conflict,"queue migration blocked");
 e={};e.submit(0,complete(0));check(!e.present(0,1)&&e.conflict,"unknown queue");
 e={};e.submit(11,{1,1,1,1,1});check(!e.present(0,1)&&e.unsupported,"split/unsupported barrier");
 e={};e.submit(11,complete(0));check(!e.present(16,17),"invalid buffer count");
 e={};e.submit(11,complete(0));check(!e.present(1,2),"wrong buffer");
 e={};for(unsigned i=0;i<12;++i){e.submit(11,complete(i%2));e.present(i%2,2);}e.submit(22,{});e.submit(11,complete(0));check(e.present(0,2)==11,"unrelated queue does not affect evidence");
 std::cout<<"backbuffer evidence checks passed\n";
}
