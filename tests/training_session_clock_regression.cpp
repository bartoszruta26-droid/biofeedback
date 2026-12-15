#include "training/TrainingSessionClock.hpp"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <limits>
#include <initializer_list>

using biofeedback::training::TrainingSessionClock;

int main()
{
    TrainingSessionClock c;
    c.reset();
    c.update(0, true);
    c.update(250, true);
    c.update(1250, false);
    c.update(3250, false);
    c.update(4250, true);
    assert(c.sessionMilliseconds() == 4250);
    assert(c.activeMilliseconds() == 1250);
    c.update(4250, true);
    c.update(4000, true);
    assert(c.activeMilliseconds() == 1250);
    c.update(10250, true);
    assert(c.sessionSeconds() == 10);
    assert(c.activeSeconds() == 7);
    c.reset();
    assert(c.sessionMilliseconds() == 0 && c.activeMilliseconds() == 0);

    const auto check = [&](std::int64_t elapsed, std::int64_t active) {
        assert(c.sessionMilliseconds() == elapsed);
        assert(c.activeMilliseconds() == active);
        assert(active >= 0 && active <= elapsed);
    };
    c.restore(-1000, -250);
    check(0, 0);
    c.restore(-1, 200);
    check(0, 0);
    c.restore(1200, -1);
    check(1200, 0);
    c.restore(1200, 1500);
    check(1200, 1200);
    c.update(1000, true);
    c.update(1200, true);
    check(1200, 1200);
    c.update(1300, false);
    check(1300, 1200);
    c.update(1500, true);
    check(1500, 1400);

    // Splitting the same active interval into short ticks must not change its duration.
    for (const bool running : {false, true}) {
        TrainingSessionClock coarse, fine;
        for (auto* clock : {&coarse, &fine}) {
            clock->restore(800, 200);
            clock->update(1000, false);
        }
        coarse.update(2001, running);
        for (std::int64_t tick = 1001; tick <= 2001; ++tick) fine.update(tick, running);
        assert(fine.sessionMilliseconds() == coarse.sessionMilliseconds());
        assert(fine.activeMilliseconds() == (running ? 1201 : 200));
        assert(fine.activeMilliseconds() == coarse.activeMilliseconds());
        assert(fine.activeSeconds() == (running ? 1 : 0));
    }

    const auto maximum = std::numeric_limits<std::int64_t>::max();
    c.restore(maximum - 10, maximum - 20);
    c.update(maximum, true);
    check(maximum, maximum - 10);
    c.update(maximum, true);
    c.update(maximum - 1, true);
    c.update(std::numeric_limits<std::int64_t>::min(), true);
    check(maximum, maximum - 10);
    assert(c.sessionSeconds() == maximum / 1000);
    // A recovered idle interval can reach the limit without adding active time.
    // Replayed or stale points must not charge that idle interval after resuming.
    c.restore(maximum - 3000, maximum - 6000);
    c.update(maximum - 1000, false);
    check(maximum - 1000, maximum - 6000);
    TrainingSessionClock resumedAtLimit;
    resumedAtLimit.restore(c.sessionMilliseconds(), c.activeMilliseconds());
    resumedAtLimit.update(maximum - 1000, true);
    resumedAtLimit.update(maximum - 1500, true);
    resumedAtLimit.update(maximum, true);
    assert(resumedAtLimit.sessionMilliseconds() == maximum);
    assert(resumedAtLimit.activeMilliseconds() == maximum - 5000);
    assert(resumedAtLimit.activeSeconds() == (maximum - 5000) / 1000);

    c.restore(maximum, maximum);
    c.update(maximum, true);
    check(maximum, maximum);
    c.restore(0, maximum);
    check(0, 0);
    c.update(maximum, true);
    check(maximum, maximum);
    c.reset();
    check(0, 0);
    c.update(100, true);
    check(100, 0);
    // Restart twice with a checkpoint taken during a pause, then after resuming.
    // A fresh clock must continue from both exact millisecond values, not zero or whole seconds.
    TrainingSessionClock uninterrupted;
    uninterrupted.update(0, true);
    uninterrupted.update(375, true);
    uninterrupted.update(880, false);
    TrainingSessionClock firstRestart;
    firstRestart.restore(uninterrupted.sessionMilliseconds(), uninterrupted.activeMilliseconds());
    assert(firstRestart.sessionMilliseconds() == 880 && firstRestart.activeMilliseconds() == 375);
    for (auto* clock : {&uninterrupted, &firstRestart}) {
        clock->update(880, true);  // Replayed checkpoint observation.
        clock->update(870, true);  // A stale observation cannot move the baseline.
        clock->update(1025, false);
        clock->update(1250, true);
    }
    assert(firstRestart.sessionMilliseconds() == 1250 && firstRestart.activeMilliseconds() == 600);
    TrainingSessionClock secondRestart;
    secondRestart.restore(firstRestart.sessionMilliseconds(), firstRestart.activeMilliseconds());
    for (auto* clock : {&uninterrupted, &secondRestart}) {
        clock->update(1460, false);
        clock->update(1880, true);
    }
    assert(secondRestart.sessionMilliseconds() == 1880 && secondRestart.activeMilliseconds() == 1020);
    assert(secondRestart.sessionMilliseconds() == uninterrupted.sessionMilliseconds());
    assert(secondRestart.activeMilliseconds() == uninterrupted.activeMilliseconds());
    assert(secondRestart.sessionSeconds() == 1 && secondRestart.activeSeconds() == 1);
    // A negative observation after reset must not backdate the new session.
    for (bool initiallyActive : {false, true}) {
        TrainingSessionClock restarted;
        restarted.restore(1234, 567);
        restarted.reset();
        restarted.update(-75, initiallyActive);
        assert(restarted.sessionMilliseconds() == 0 && restarted.activeMilliseconds() == 0);
        restarted.update(100, false);
        assert(restarted.sessionMilliseconds() == 100 && restarted.activeMilliseconds() == 0);
        restarted.update(225, true);
        assert(restarted.sessionMilliseconds() == 225 && restarted.activeMilliseconds() == 125);
    }
    // Mixed active/idle intervals with deterministic restart and stale observations.
    for (std::uint32_t seed = 1; seed <= 10; ++seed) {
        std::uint32_t rng = seed;
        TrainingSessionClock live, resumed;
        live.restore(0, 0);
        resumed.restore(0, 0);
        std::int64_t elapsed = 0, active = 0;
        for (int i = 0; i < 250; ++i) {
            rng = rng * 1664525u + 1013904223u;
            const std::int64_t delta = 1 + (rng % 997u);
            const bool running = (rng & 0x10000u) != 0;
            elapsed += delta;
            if (running) active += delta;
            live.update(elapsed, running);
            resumed.update(elapsed, running);
            resumed.update(elapsed, !running);
            resumed.update(elapsed - delta, !running);
            if (i % 7 == 0) {
                TrainingSessionClock fresh;
                fresh.restore(resumed.sessionMilliseconds(), resumed.activeMilliseconds());
                resumed = fresh;
            }
            assert(live.sessionMilliseconds() == elapsed);
            assert(live.activeMilliseconds() == active);
            assert(resumed.sessionMilliseconds() == elapsed);
            assert(resumed.activeMilliseconds() == active);
            assert(resumed.sessionSeconds() == elapsed / 1000);
            assert(resumed.activeSeconds() == active / 1000);
        }
    }
    return 0;
}
