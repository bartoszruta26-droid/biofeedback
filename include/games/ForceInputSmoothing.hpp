#pragma once
#include "sensor/SerialProtocolConfig.hpp"
#include <cmath>

namespace games {
// Preserve the legacy gain at the nominal hardware sample rate, but use
// actual admitted-sample intervals for the exponential response.
// This is GUI-arrival timing, not a sensor acquisition timestamp.
inline double forceSmoothingGain(double nominalGain, double elapsedSeconds) {
    return -std::expm1(std::log1p(-nominalGain) * elapsedSeconds *
                       sensor::protocol::DefaultSampleRateHz);
}
inline double nominalForceSampleSeconds() {
    return 1.0 / sensor::protocol::DefaultSampleRateHz;
}
} // namespace games
