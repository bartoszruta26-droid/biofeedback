#pragma once
#include <algorithm>
#include <cmath>

namespace games::controlGuide {
inline double depthForce(double nominal, double current, double depthPerPercent)
{
    return std::clamp(nominal - 0.07 * current / depthPerPercent, 0.0, 100.0);
}

inline double trimForce(double current)
{
    return 50.0 - 32.0 * 0.08 * current / 0.30;
}

inline int approachLimit(double speedLimit, double neutral, double switchForce)
{
    return int(std::floor(neutral + speedLimit * (switchForce - neutral) / 0.30));
}
}
