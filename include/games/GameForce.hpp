#pragma once
#include <algorithm>
#include <cmath>
#include <limits>
namespace games {
inline double forcePercent(double newtons, double reference) {
    if (!std::isfinite(newtons) || !std::isfinite(reference) || reference <= 0.0)
        return std::numeric_limits<double>::quiet_NaN();
    return 100.0 * std::min(1.0, std::abs(newtons) / reference);
}
}
