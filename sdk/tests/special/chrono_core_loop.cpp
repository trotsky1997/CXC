// SPDX-License-Identifier: Apache-2.0
// Consumer source: add the CX repository's support directory to the include path.
#include <cx/async/loop.hpp>
#include <chrono>
#ifndef __CX_FREESTANDING_CHRONO
#error "this consumer must use the newly assembled standalone chrono SDK"
#endif

namespace {
using cx::async::EventLoop;
using namespace std::chrono;

bool due_timer_order() {
    EventLoop loop;
    int order = 0;
    bool ordered = true;
    const auto now = EventLoop::clock::now();
    const auto later = loop.schedule_at(now, [&] { ordered = ordered && order == 1; ++order; });
    const auto earlier = loop.schedule_at(now - nanoseconds(1), [&] { ordered = ordered && order == 0; ++order; });
    if (!later || !earlier) return false;
    const auto first = loop.run_one();
    const auto second = loop.run_one();
    const auto idle = loop.poll_one();
    return first && *first && second && *second && idle && !*idle && ordered && order == 2;
}

bool future_timer_uses_absolute_wait() {
    EventLoop loop;
    const auto end = EventLoop::clock::now() + milliseconds(2);
    bool fired = false;
    bool premature = false;
    const auto timer = loop.schedule_at(end, [&] {
        premature = EventLoop::clock::now() < end;
        fired = true;
    });
    if (!timer) return false;
    // run_one reaches Core's condition_variable::wait_until(predicate) path.
    const auto step = loop.run_one();
    return step && *step && fired && !premature && EventLoop::clock::now() >= end;
}

bool relative_and_cancelled_timers() {
    EventLoop loop;
    unsigned calls = 0;
    const auto immediate = loop.schedule_after(nanoseconds(-1), [&] { ++calls; });
    if (!immediate) return false;
    const auto step = loop.run_one();
    if (!step || !*step || calls != 1) return false;
    const auto distant = loop.schedule_after(hours::max(), [&] { ++calls; });
    if (!distant || !loop.cancel(*distant) || loop.cancel(*distant)) return false;
    const auto idle = loop.poll_one();
    return idle && !*idle && calls == 1;
}
}

int main() {
    if (!due_timer_order()) return 1;
    if (!future_timer_uses_absolute_wait()) return 2;
    if (!relative_and_cancelled_timers()) return 3;
    return 0;
}
