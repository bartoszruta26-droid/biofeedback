#pragma once

#include "games/CarRaceRules.hpp"

inline bool checkCarRaceRules()
{
    using namespace games::race;
    int visits[3]{};
    for (unsigned i = 0; i < 24; ++i) {
        const int lane = trafficLane(i);
        if (lane < 0 || lane > 2 || lane == trafficLane(i+1)) return false;
        ++visits[lane];
    }
    for (int count : visits) if (count != 8) return false;
    constexpr double distances[] = {0, 10, 2499, 4500, 4750, 4999, 5000, 9999, 15000, 25000};
    constexpr int stages[] = {1,1,1,1,1,1,2,2,4,6};
    constexpr int remaining[] = {500,499,251,50,25,1,500,1,500,500};
    constexpr double fractions[] = {0,.002,.4998,.9,.95,.9998,0,.9998,0,0};
    constexpr double blends[] = {0,0,0,0,.5,.999988016,0,.999988016,0,0};
    constexpr double speeds[] = {170,170.09,192.491,210.5,212.75,214.991,215,259.991,305,360};
    constexpr int lanes[] = {0,0,1,1,1,1,2,2,0,2};
    constexpr double forces[] = {.38,.381,.299,.30,.70,.701,.619,.62,1,0};
    constexpr int targets[] = {0,1,0,1,1,2,1,2,1,1};
    constexpr double holds[] = {0,.1,.2,.249,.25,.3,.8,1.2,1.20001,2};
    constexpr double charges[] = {0,.4,.8,.996,1,1,1,1,1,1};
    constexpr double alphas[] = {-1,0,.1,.2,.5,.99,1,1.1,2,NAN};
    constexpr double frames[] = {0,0,.1,.2,.5,.99,1,1,1,1};
    constexpr int sizes[] = {0,20,100,149,150,219,220,439,440,1080};
    constexpr int rows[] = {1,2,2,3,3,3,3,5,5,11};
    constexpr int footers[] = {0,0,0,0,24,24,48,48,48,48};
    constexpr double gauges[] = {0,0,33,55.05,55.5,86.55,87,112,112,112};
    const auto nearValue = [](double a, double b) { return std::abs(a-b) < 1e-8; };
    for (int i = 0; i < 10; ++i) {
        const double d = distances[i];
        if (stage(d) != stages[i] || metresLeft(d) != remaining[i] ||
            !nearValue(progress(d), fractions[i])) return false;
        if (steer(lanes[i], forces[i]) != targets[i] ||
            canRelease(holds[i]) != (i >= 4 && i <= 7) ||
            !nearValue(charge(holds[i]), charges[i])) return false;
        const double dt = (i + 1) * .005;
        if (!nearValue(speed(d), speeds[i]) || !nearValue(frameAlpha(alphas[i]), frames[i]) ||
            !nearValue(ease(ease(0, 2, dt), 2, dt), 2 - 2 * std::exp(-22 * dt))) return false;
        if (compact(sizes[i]) != (i < 8) || footerHeight(sizes[i]) != footers[i] ||
            !nearValue(gaugeWidth(sizes[i]), gauges[i])) return false;
        if (treeRows(sizes[i]) != rows[i] || !nearValue(dusk(d), blends[i]) ||
            !nearValue(depth(i * 100 - 200, 600, 100), std::clamp((i-1)/7.0, 0.0, 1.0))) return false;
    }
    return true;
}
