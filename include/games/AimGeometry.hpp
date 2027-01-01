#pragma once

namespace games::aim {
inline constexpr double spikeRadius = 0.48;

inline int spikeColumn(int center, int row)
{
    return center + ((row / 4) % 2 == 0 ? -1 : 1);
}

inline double columnX(double axis, double pitch, double column)
{
    return axis + (column - 4.0) * pitch;
}

inline double flightY(double y, double vy, double gravity, double time)
{
    return y + vy * time + 0.5 * gravity * time * time;
}
}
