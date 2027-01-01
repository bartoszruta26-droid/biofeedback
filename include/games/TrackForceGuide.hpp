#pragma once
#include <QString>
#include <algorithm>
#include <cmath>

namespace games::track {
struct Guide {
    int low;
    int high;
    int direction;
};

inline Guide guide(double force, double targetY, double tolerance, double height)
{
    if (height <= 0.0) return {0,100,0};
    const double center = 100.0 * (height-targetY) / height;
    const double radius = 100.0 * tolerance / height;
    const double delta = height*(1.0-force) - targetY;
    constexpr double epsilon = 1e-9;
    return {
        std::clamp(int(std::ceil(center-radius-epsilon)), 0, 100),
        std::clamp(int(std::floor(center+radius+epsilon)), 0, 100),
        delta > tolerance+epsilon ? 1 : delta < -tolerance-epsilon ? -1 : 0
    };
}

inline QString prompt(double force, double targetY, double tolerance, double height,
                      double cursorY, const QString& feedback)
{
    if (height <= 0) return feedback;
    const Guide g = guide(force,targetY,tolerance,height);
    if (!g.direction && std::abs(cursorY-targetY) <= tolerance) {
        if (feedback.startsWith(QStringLiteral("Dobrze"))) return feedback;
        return QStringLiteral("Utrzymaj • %1–%2%").arg(g.low).arg(g.high);
    }
    const QString action = g.direction > 0 ? QStringLiteral("Zwiększ ↑") :
        g.direction < 0 ? QStringLiteral("Zmniejsz ↓") : QStringLiteral("Utrzymaj • kursor dojeżdża");
    return QStringLiteral("%1  •  %2–%3%").arg(action).arg(g.low).arg(g.high);
}
}
