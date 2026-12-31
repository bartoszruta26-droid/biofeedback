#pragma once
#include <cmath>

namespace games::paddle {
// Fold the projected ball centre back between the two side walls.
inline double rebound(double projected, double extent, double radius)
{
    const double span = extent - 2*radius;
    if (span <= 0) return extent/2;
    const double phase = std::fmod(std::abs(projected-radius), 2*span);
    return radius + span - std::abs(span-phase);
}
}
