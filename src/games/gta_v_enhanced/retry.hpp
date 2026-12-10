#pragma once
#include <chrono>
namespace aurora::enhanced {
// Only used after a validated script callback. A fault is terminal, never retried.
class Retry {
public:
    using Clock=std::chrono::steady_clock;
    using Time=Clock::time_point;
    static constexpr auto interval=std::chrono::seconds(1);
    static constexpr unsigned max_table_attempts=5;
    bool due(Time now) const noexcept {return !terminal_&&(!scheduled_||now>=next_);}
    void defer(Time now) noexcept {scheduled_=true;next_=now+interval;}
    void ready() noexcept {scheduled_=false;}
    void fault() noexcept {terminal_=true;}
    bool unresolved_table(Time now) noexcept {
        if(terminal_)return false;
        if(++table_failures_>=max_table_attempts){fault();return false;}
        defer(now);return true;
    }
    bool terminal() const noexcept{return terminal_;}
private:
    bool terminal_=false,scheduled_=false;
    unsigned table_failures_=0;
    Time next_{};
};
}
