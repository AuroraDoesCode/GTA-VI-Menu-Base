#include "core/notifications.hpp"
#include "ui/notification_layout.hpp"
#include <cassert>
#include <iostream>
using namespace aurora;
using namespace std::chrono_literals;
int main() {
    Notifications q;
    const Notifications::Time t{};
    assert(q.push(" ~Test\nnotice~ ", NoticeTone::Info, false, t));
    assert(q.items()[0].message == "Test notice");
    assert(!q.push("Test notice", NoticeTone::Info, false, t + 499ms));
    assert(q.push("Test notice", NoticeTone::Info, false, t + 500ms));
    q.push("warning", NoticeTone::Warning, false, t + 600ms);
    q.push("error", NoticeTone::Error, false, t + 700ms);
    assert(q.items().size() == 3);
    q.push("preview 1", NoticeTone::Info, true, t + 800ms);
    q.push("preview 2", NoticeTone::Success, true, t + 900ms);
    assert(q.items().size() == 3 && q.items().back().message == "preview 2");
    assert(Notifications::progress(q.items().back(), t + 900ms) == 1.f);
    assert(Notifications::opacity(q.items().back(), t + 900ms, true) >= .88f);
    q.expire(t + 5100ms);
    assert(q.items().empty());
    assert(Notifications::clean(std::string(200, 'x')).size() == 140);
    assert(Notifications::clean(" \n~") == "An unexpected error occurred");
    q.push("clear", NoticeTone::Info, false, t); q.clear(); assert(q.items().empty());
    const auto large = notification_layout(1920, 1080, 3);
    assert(large.x == 1476 && large.y == 24 && large.width == 420 && large.count == 3);
    assert(large.y + 2 * (large.height + large.gap) + large.height <= 1080 - 24);
    const auto small = notification_layout(640, 360, 3);
    assert(small.x + small.width == 640 - 24 && small.count == 3);
    assert(notification_layout(640, 200, 3).count == 1);
    assert(notification_layout(200, 720, 3).count == 0);
    assert(notification_layout(1920, 1080, 0).count == 0);
    std::cout << "Notification queue and top-right layout tests passed\n";
}
