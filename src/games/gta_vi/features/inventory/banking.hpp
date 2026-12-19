#pragma once
#include <cstdint>
#include <algorithm>

namespace aurora::vi::banking {

inline constexpr std::int64_t wallet_limit=20000, bank_limit=999999999, plausible_limit=1000000000000LL;
enum class Account { Wallet, Bank };
enum class Operation { Add, TopUp };
struct Request { Account account=Account::Bank; Operation operation=Operation::Add; std::int64_t amount=0; };
struct Owner {
    std::uint64_t low=0,high=0,inventory=0,storage=0,query=0;
    std::uint32_t id=0;
    bool valid() const noexcept {return (low||high)&&inventory&&storage&&query;}
    bool operator==(const Owner&)const=default;
};
struct Balances {
    std::int64_t wallet=-1,bank=-1,stash=-1,total=-1;
    bool valid() const noexcept {
        return wallet>=0&&bank>=0&&stash>=0&&total>=0&&wallet<=plausible_limit&&bank<=plausible_limit&&stash<=plausible_limit&&total<=plausible_limit;
    }
    std::int64_t for_account(Account a) const noexcept {return a==Account::Wallet?wallet:bank;}
};
struct Observation {Owner owner{};Balances balances{};bool valid()const noexcept{return owner.valid()&&balances.valid();}};
struct Capabilities {bool read=false,wallet=false,bank=false;};
enum class Submit {Committed, NotReady, Refused, Full, Fault};
struct Receipt {Submit result=Submit::NotReady;std::int64_t accepted=0;};
inline constexpr std::int64_t limit(Account a) noexcept {return a==Account::Wallet?wallet_limit:bank_limit;}
inline constexpr bool valid(Request r) noexcept {
    return (r.account==Account::Wallet||r.account==Account::Bank)&&
        (r.operation==Operation::Add||r.operation==Operation::TopUp)&&r.amount>0&&r.amount<=limit(r.account);
}
enum class PlanResult {Ready, Invalid, Already, WouldLower, AtLimit};
struct Plan {PlanResult result=PlanResult::Invalid;std::int64_t wanted=0,amount=0;};
inline constexpr Plan plan(Request r,std::int64_t balance) noexcept {
    if(!valid(r)||balance<0||balance>plausible_limit)return {};
    if(r.operation==Operation::TopUp&&r.amount<balance)return {PlanResult::WouldLower};
    if(r.operation==Operation::TopUp&&r.amount==balance)return {PlanResult::Already};
    if(balance>=limit(r.account))return {PlanResult::AtLimit};
    const auto wanted=r.operation==Operation::TopUp?r.amount-balance:r.amount;
    return {PlanResult::Ready,wanted,std::min(wanted,limit(r.account)-balance)};
}
struct Status {
    Balances balances{};
    bool available=false,wallet_available=false,bank_available=false,busy=false;
    Account account=Account::Bank;
    std::int64_t requested=0,accepted=0,before=-1,after=-1;
    std::uint64_t completion=0;
    bool confirmed=false;
    const char* message="Banking unavailable";
};


class Controller {
    enum class Phase {Idle,Queued,Verify} phase_=Phase::Idle;
    Status state_{};
    Observation observation_{};
    Owner owner_{};
    Request request_{};
    std::int64_t wanted_=0;
    std::uint64_t observed_at_=0,queued_at_=0,committed_at_=0;
    bool observed_=false;
    void finish(const char* message,bool confirmed=false) noexcept {
        phase_=Phase::Idle;state_.message=message;state_.confirmed=confirmed;++state_.completion;
    }
    void clear_observation() noexcept {observation_={};observed_=false;}
    bool same_ped(std::uint64_t lo,std::uint64_t hi)const noexcept {
        return observed_&&observation_.owner.low==lo&&observation_.owner.high==hi;
    }
public:
    bool busy() const noexcept{return phase_!=Phase::Idle;}
    Status status(Capabilities caps,std::uint64_t lo,std::uint64_t hi,std::uint64_t now,bool safe)const noexcept {
        auto s=state_;s.busy=busy();
        s.available=safe&&caps.read&&same_ped(lo,hi)&&observation_.valid()&&now>=observed_at_&&now-observed_at_<=1500;
        s.balances=s.available?observation_.balances:Balances{};
        s.wallet_available=s.available&&caps.wallet&&!s.busy;
        s.bank_available=s.available&&caps.bank&&!s.busy;
        if(!s.busy&&s.completion==0){
            if(s.available)s.message=(caps.wallet||caps.bank)?"Select an account and amount":"Balances available; currency transaction contracts unavailable";
            else s.message=caps.read?"Waiting for active inventory":"Banking unavailable on this build";
        }
        return s;
    }
    bool enqueue(Request r,Capabilities caps,std::uint64_t lo,std::uint64_t hi,std::uint64_t now,bool safe) noexcept {
        const auto s=status(caps,lo,hi,now,safe);
        if(!valid(r)||!(r.account==Account::Wallet?s.wallet_available:s.bank_available))return false;
        request_=r;owner_=observation_.owner;queued_at_=now;phase_=Phase::Queued;
        state_.account=r.account;state_.requested=r.amount;state_.accepted=0;state_.before=state_.after=-1;
        state_.confirmed=false;state_.message="Banking request queued";
        return true;
    }
    void cancel() noexcept {
        if(busy())finish(phase_==Phase::Verify?"Banking stopped after submit; inspect balance before retrying":"Banking request cancelled");
        clear_observation();
    }
    template<class Api>
    void tick(Api& api,std::uint64_t lo,std::uint64_t hi,std::uint64_t now,bool safe) noexcept {
        if(!safe||!api.capabilities().read){cancel();return;}
        if(busy()&&(lo!=owner_.low||hi!=owner_.high)){cancel();return;}
        if(!same_ped(lo,hi))clear_observation();
        if(!busy()&&observed_&&now>=observed_at_&&now-observed_at_<1000)return;
        const auto obs=api.observe(lo,hi);
        if(obs.valid()&&obs.owner.low==lo&&obs.owner.high==hi){observation_=obs;observed_=true;observed_at_=now;}
        else clear_observation();
        if(!busy())return;
        if(!observed_||observation_.owner!=owner_){
            if(phase_==Phase::Queued)finish("Inventory changed or unavailable; request not submitted");
            else finish("Balance verification stopped; inspect account before retrying");
            return;
        }
        const auto current=observation_.balances.for_account(request_.account);
        if(phase_==Phase::Queued){
            if(now<queued_at_||now-queued_at_>1500){finish("Banking request expired");return;}
            state_.before=state_.after=current;
            const auto p=plan(request_,current);
            if(p.result==PlanResult::Already){finish("Balance already at target",true);return;}
            if(p.result==PlanResult::WouldLower){finish("Top-up cannot lower an account balance");return;}
            if(p.result==PlanResult::AtLimit){finish("Account at Aurora's balance limit");return;}
            if(p.result!=PlanResult::Ready){finish("Invalid balance or amount");return;}
            wanted_=p.wanted;
            const auto receipt=api.credit(owner_,request_.account,p.amount,current);
            if(receipt.result!=Submit::Committed){
                switch(receipt.result){
                case Submit::NotReady:finish("Inventory not ready");break;
                case Submit::Refused:finish("Game refused currency transaction");break;
                case Submit::Full:finish("Account full or no compatible currency slot");break;
                case Submit::Fault:finish("Currency transaction fault; banking disabled, check balance");break;
                default:finish("Currency transaction not committed");break;
                }
                return;
            }
            if(receipt.accepted<=0||receipt.accepted>p.amount){finish("Transaction returned unexpected amount; inspect balance");return;}
            state_.accepted=receipt.accepted;committed_at_=now;phase_=Phase::Verify;
            state_.message="Transaction accepted; verifying account balance";return;
        }
        state_.after=current;
        const auto delta=current-state_.before;
        if(now<committed_at_||now-committed_at_>5000){
            finish("Balance verification window expired; inspect account before retrying");return;
        }
        if(delta==state_.accepted){
            if(request_.account==Account::Wallet)api.wallet_updated(observation_);
            finish(delta==wanted_?"Success: requested balance increase verified":"Partial credit: account accepted less than requested",delta==wanted_);
        }else if(delta<0||delta>state_.accepted){
            finish("Unexpected balance change; inspect account before retrying");
        }else if(now-committed_at_>=5000){
            if(delta>0&&request_.account==Account::Wallet)api.wallet_updated(observation_);
            finish(delta>0?"Partial balance increase observed":"No balance increase confirmed; check account before retrying");
        }
    }
};
}
