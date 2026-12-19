#include "games/gta_vi/features/inventory/banking.hpp"
#include "core/game_api.hpp"
#include <cassert>
#include <string_view>
#include <iostream>
using namespace aurora::vi::banking;

struct Mock {
    Capabilities caps{true,true,true};
    Observation obs{{1,2,3,4,5,6},{100,250,50,400}};
    Receipt next{Submit::Committed,0};
    int submits=0,huds=0,samples=0;
    std::int64_t submitted=0;
    Account account=Account::Wallet;
    Capabilities capabilities() const noexcept{return caps;}
    Observation observe(std::uint64_t,std::uint64_t)noexcept{++samples;return obs;}
    Receipt credit(const Owner& owner,Account a,std::int64_t amount,std::int64_t before)noexcept{
        assert(owner==obs.owner&&before==obs.balances.for_account(a));++submits;account=a;submitted=amount;
        return {next.result,next.accepted?next.accepted:amount};
    }
    void wallet_updated(const Observation&)noexcept{++huds;}
};
static Status view(const Controller& c,const Mock& m,std::uint64_t now,bool safe=true){return c.status(m.caps,1,2,now,safe);}
static bool enqueue(Controller& c,Mock& m,Request r,std::uint64_t now){return c.enqueue(r,m.caps,1,2,now,true);}
int main(){
    static_assert(plan({Account::Wallet,Operation::Add,500},19900).amount==100);
    static_assert(plan({Account::Bank,Operation::TopUp,1000},250).amount==750);
    static_assert(plan({Account::Bank,Operation::TopUp,1000},1000).result==PlanResult::Already);
    static_assert(plan({Account::Bank,Operation::TopUp,1000},1200).result==PlanResult::WouldLower);
    static_assert(plan({Account::Bank,Operation::Add,1},bank_limit).result==PlanResult::AtLimit);
    static_assert(!valid({Account::Bank,Operation::Add,bank_limit+1}));
    static_assert(!valid({static_cast<Account>(99),Operation::Add,1}));
    Controller c;Mock m;
    assert(!enqueue(c,m,{Account::Bank,Operation::Add,1000},0));
    c.tick(m,1,2,100,true);auto s=view(c,m,100);assert(s.available&&s.wallet_available&&s.bank_available&&s.balances.bank==250);
    assert(std::string_view(s.message)=="Select an account and amount");
    assert(!view(c,m,1701).available);assert(!view(c,m,100,false).available);
    c.tick(m,1,2,200,true);assert(m.samples==1);
    assert(enqueue(c,m,{Account::Bank,Operation::TopUp,1000},200));
    assert(!enqueue(c,m,{Account::Wallet,Operation::Add,1},201));
    c.tick(m,1,2,250,true);assert(m.submits==1&&m.account==Account::Bank&&m.submitted==750);
    assert(view(c,m,250).busy&&view(c,m,250).before==250);
    c.tick(m,1,2,500,true);assert(c.busy()&&m.submits==1);
    m.obs.balances.bank=1000;c.tick(m,1,2,750,true);
    s=view(c,m,750);assert(!s.busy&&s.confirmed&&s.after==1000&&s.completion==1&&m.huds==0&&m.submits==1);

    assert(enqueue(c,m,{Account::Wallet,Operation::Add,300},800));
    c.tick(m,1,2,850,true);m.obs.balances.wallet=400;c.tick(m,1,2,1100,true);
    assert(view(c,m,1100).confirmed&&m.huds==1&&m.submits==2);

    m.next={Submit::Committed,50};
    assert(enqueue(c,m,{Account::Bank,Operation::Add,100},1150));
    c.tick(m,1,2,1200,true);m.obs.balances.bank=1050;c.tick(m,1,2,1450,true);
    s=view(c,m,1450);assert(!s.confirmed&&!s.busy&&s.accepted==50&&s.after==1050&&m.submits==3);

    m.next={Submit::Committed,0};
    assert(enqueue(c,m,{Account::Bank,Operation::Add,100},1500));
    c.tick(m,1,2,1550,true);c.tick(m,1,2,4000,true);assert(c.busy());
    c.tick(m,1,2,6550,true);assert(!c.busy()&&!view(c,m,6550).confirmed&&m.submits==4);

    assert(enqueue(c,m,{Account::Bank,Operation::TopUp,1050},6600));
    c.tick(m,1,2,6650,true);assert(view(c,m,6650).confirmed&&m.submits==4);
    assert(enqueue(c,m,{Account::Bank,Operation::TopUp,1000},6700));
    c.tick(m,1,2,6750,true);assert(!view(c,m,6750).confirmed&&m.submits==4);

    m.next={Submit::Full,0};assert(enqueue(c,m,{Account::Bank,Operation::Add,1},6800));
    c.tick(m,1,2,6850,true);assert(!c.busy()&&!view(c,m,6850).confirmed&&m.submits==5);

    m.next={Submit::Committed,0};assert(enqueue(c,m,{Account::Bank,Operation::Add,10},6900));
    ++m.obs.owner.storage;c.tick(m,1,2,6950,true);assert(!c.busy()&&m.submits==5);
    assert(enqueue(c,m,{Account::Bank,Operation::Add,10},7000));
    c.tick(m,1,2,7050,true);assert(c.busy()&&m.submits==6);

    m.obs.owner.low=9;c.tick(m,9,2,7100,true);assert(!c.busy()&&!view(c,m,7100).confirmed);
    assert(!enqueue(c,m,{Account::Bank,Operation::Add,10},7100));
    m.obs.owner.low=1;c.tick(m,1,2,7200,true);

    m.caps.bank=false;assert(!enqueue(c,m,{Account::Bank,Operation::Add,10},7200));
    assert(enqueue(c,m,{Account::Wallet,Operation::Add,10},7200));
    c.tick(m,1,2,9000,true);assert(!c.busy()&&m.submits==6);
    assert(enqueue(c,m,{Account::Wallet,Operation::Add,10},9000));
    c.tick(m,1,2,9050,false);assert(!c.busy()&&m.submits==6&&!view(c,m,9050,false).available);
    Controller late;Mock x;
    late.tick(x,1,2,100,true);assert(enqueue(late,x,{Account::Bank,Operation::Add,100},150));
    late.tick(x,1,2,200,true);x.obs.balances.bank+=100;
    late.tick(x,1,2,5300,true);assert(!view(late,x,5300).confirmed&&!late.busy());
    Controller unexpected;Mock y;
    unexpected.tick(y,1,2,100,true);assert(enqueue(unexpected,y,{Account::Wallet,Operation::Add,100},150));
    unexpected.tick(y,1,2,200,true);y.obs.balances.wallet+=101;
    unexpected.tick(y,1,2,450,true);assert(!view(unexpected,y,450).confirmed&&y.huds==0);
    Controller fault;Mock z;fault.tick(z,1,2,100,true);
    assert(enqueue(fault,z,{Account::Bank,Operation::Add,10},150));
    z.next={Submit::Fault,0};fault.tick(z,1,2,200,true);
    assert(!fault.busy()&&!view(fault,z,200).confirmed&&z.submits==1);
    std::cout<<"Story banking: plans, cap, ownership, transaction routing, delayed readback, partial/failed credits, and cancellation passed\n";
}
