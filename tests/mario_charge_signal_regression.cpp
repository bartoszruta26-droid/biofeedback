#include "games/MarioChargeSignal.hpp"

#include <chrono>
#include <cstdlib>
#include <iostream>
#include <limits>

using games::MarioChargeSignal;
using namespace std::chrono_literals;
using Edge = MarioChargeSignal::Edge;

#define CHECK(condition) do { \
    if (!(condition)) { std::cerr << "line " << __LINE__ << ": " << #condition << '\n'; \
        return EXIT_FAILURE; } \
} while (false)

int main()
{
    const MarioChargeSignal::Clock::time_point t{};
    constexpr double threshold = 30.0;
    MarioChargeSignal s;

    CHECK(!s.expire(t));
    CHECK(s.accept(t, 40, threshold) == Edge::Press);
    CHECK(s.accept(t + 100ms, 24, threshold) == Edge::Held);
    CHECK(s.accept(t + 200ms, std::numeric_limits<double>::quiet_NaN(), threshold) == Edge::Ignored);
    CHECK(!s.expire(t + 449ms)); // 349 ms after the last finite sample.
    CHECK(s.expire(t + 450ms)); // Exact 350 ms boundary.
    CHECK(!s.expire(t + 451ms));
    CHECK(s.accept(t + 452ms, 100, threshold) == Edge::Ignored);
    CHECK(s.expire(t + 802ms)); // A second dropout must preserve the interlock.
    CHECK(s.accept(t + 810ms, 100, threshold) == Edge::Ignored);
    CHECK(s.accept(t + 820ms, 24, threshold) == Edge::Ignored);
    CHECK(s.accept(t + 830ms, 0, threshold) == Edge::Ignored); // No synthetic jump.
    CHECK(s.accept(t + 840ms, 25, threshold) == Edge::Neutral);
    CHECK(s.accept(t + 850ms, 30, threshold) == Edge::Press);
    CHECK(s.accept(t + 860ms, 24, threshold) == Edge::Held);
    CHECK(s.accept(t + 870ms, 20, threshold) == Edge::Release);

    // Loss of an idle signal is not an abandoned press.
    CHECK(s.expire(t + 1220ms));
    CHECK(s.accept(t + 1230ms, 30, threshold) == Edge::Press);
    s = {};
    CHECK(!s.expire(t + 2000ms));
    CHECK(s.accept(t + 2001ms, 30, threshold) == Edge::Press);
    std::cout << "Mario charge signal: 20 deterministic assertions passed\n";
    return EXIT_SUCCESS;
}
