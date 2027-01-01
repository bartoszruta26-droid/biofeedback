#pragma once
#include <cmath>
#include "StageObstacle.hpp"

namespace games::paddle {
// Fold the projected ball centre back between the two side walls.
inline double rebound(double projected, double extent, double radius)
{
    const double span = extent - 2*radius;
    if (span <= 0) return extent/2;
    const double phase = std::fmod(std::abs(projected-radius), 2*span);
    return radius + span - std::abs(span-phase);
}

// Predict the transverse coordinate without advancing the actual hazard.
// Use the cheap folded path outside events. Bound the preview to two seconds.
inline double intercept(double pos, double velocity, double eta, double extent,
                        double radius, LiveHazard live, double driftScale)
{
    if (!live.course || live.time + eta <= 4.0 || live.time >= 7.0)
        return rebound(pos + velocity*eta, extent, radius);

    constexpr double step = 1.0/240.0;
    for (int i = 0; i < 480 && eta > 0.0; ++i) {
        const double dt = std::min(step, eta);
        live.tick(step);
        pos += (velocity + live.current()*extent*driftScale)*dt;
        if (pos < radius) {
            pos = radius;
            velocity = std::abs(velocity);
        } else if (pos > extent-radius) {
            pos = extent-radius;
            velocity = -std::abs(velocity);
        }
        eta -= dt;
    }
    return pos;
}

// Keep the previous direction around the centre to avoid sensor chatter.
inline double serveVelocity(double vx, double centre, double width)
{
    if (centre < width*0.45) return std::abs(vx);
    if (centre > width*0.55) return -std::abs(vx);
    return vx;
}
}
