#pragma once

namespace games {
struct FlightGap {
    double top;
    double bottom;

    bool contains(double y) const { return y >= top && y <= bottom; }
};

inline FlightGap flightGap(float center, float height, double radius)
{
    return {center - height * 0.5f + radius, center + height * 0.5f - radius};
}
}
