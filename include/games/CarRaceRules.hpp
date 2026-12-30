#pragma once

#include <algorithm>
#include <cmath>

namespace games::race {

// Distances are in tenths of a metre.
constexpr double leg = 5000.0;
inline int stage(double distance) { return 1 + static_cast<int>(distance / leg); }
inline double progress(double distance) { return std::fmod(distance, leg) / leg; }
inline int metresLeft(double distance)
{
    return static_cast<int>(std::ceil((leg - std::fmod(distance, leg)) / 10.0));
}

// Balanced 24-event route. Every lane appears eight times and neighbours differ.
inline int trafficLane(unsigned index)
{
    constexpr int route[] = {1,0,2,1,2,0,1,2,0,2,1,0,2,0,1,0,2,1,0,1,2,1,0,2};
    return route[index % 24];
}

inline int steer(int lane, double force)
{
    if (lane == 0) return force > 0.38 ? 1 : 0;
    if (lane == 2) return force < 0.62 ? 1 : 2;
    return force < 0.30 ? 0 : force > 0.70 ? 2 : 1;
}

// Allow for accumulated rounding at the inclusive gesture boundaries.
inline bool canRelease(double seconds)
{
    return seconds >= 0.25 - 1e-9 && seconds <= 1.2 + 1e-9;
}
inline double charge(double seconds) { return std::clamp(seconds * 4.0, 0.0, 1.0); }

inline double speed(double distance) { return std::min(360.0, 170.0 + distance * 0.009); }
inline double ease(double lane, int target, double dt)
{
    return lane + (target - lane) * -std::expm1(-dt * 11.0);
}
inline double frameAlpha(double alpha)
{
    return std::isfinite(alpha) ? std::clamp(alpha, 0.0, 1.0) : 1.0;
}

inline bool compact(int width) { return width < 440; }
inline double gaugeWidth(double width) { return std::clamp(width * 0.45 - 12.0, 0.0, 112.0); }
inline int footerHeight(int height) { return height >= 220 ? 48 : height >= 150 ? 24 : 0; }

inline double depth(double y, double height, double pitch)
{
    return std::clamp((y + pitch) / (height + pitch), 0.0, 1.0);
}
inline int treeRows(int height) { return (height + 117) / 118 + 1; }
// Blend towards the next palette over the last 50 m.
inline double dusk(double distance)
{
    const double t = std::clamp((progress(distance) - 0.9) * 10.0, 0.0, 1.0);
    return t * t * (3.0 - 2.0 * t);
}

} // namespace games::race
