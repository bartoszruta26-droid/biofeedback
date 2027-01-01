#pragma once
#include <cmath>

namespace games {
enum class PulseCue { Hold, Increase, Release, TooStrong, TooLong };

inline PulseCue pulseCue(double elapsed, double minimum, double maximum,
                         double peak, double lower, double upper)
{
    if (elapsed > maximum) return PulseCue::TooLong;
    if (peak > upper) return PulseCue::TooStrong;
    if (peak < lower) return PulseCue::Increase;
    return elapsed < minimum ? PulseCue::Hold : PulseCue::Release;
}

inline int holdMilliseconds(double elapsed, double minimum)
{
    return elapsed < minimum ? int(std::ceil((minimum-elapsed)*1000.0)) : 0;
}
}
