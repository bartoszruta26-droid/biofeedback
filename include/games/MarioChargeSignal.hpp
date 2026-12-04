#ifndef GAMES_MARIOCHARGESIGNAL_HPP
#define GAMES_MARIOCHARGESIGNAL_HPP

#include <chrono>
#include <cmath>
#include <optional>

namespace games {

class MarioChargeSignal
{
public:
    using Clock = std::chrono::steady_clock;
    enum class Edge { Ignored, Neutral, Press, Held, Release };

    bool expire(Clock::time_point now)
    {
        // Gameplay watchdog based on elapsed time, not simulation dt.
        if (!m_lastSample || now - *m_lastSample < std::chrono::milliseconds(350))
            return false;
        m_awaitRelease = m_awaitRelease || m_pressed;
        m_pressed = false;
        m_lastSample.reset();
        return true;
    }

    // The owner calls expire() before accepting a new sample and clears any
    // displayed charge when the previous gesture expires.
    Edge accept(Clock::time_point now, double force, double pressThreshold)
    {
        if (!std::isfinite(force))
            return Edge::Ignored;
        m_lastSample = now;
        const double releaseThreshold = pressThreshold * 0.67;
        if (m_awaitRelease) {
            if (force <= releaseThreshold)
                m_awaitRelease = false;
            return Edge::Ignored;
        }
        if (m_pressed) {
            if (force > releaseThreshold)
                return Edge::Held;
            m_pressed = false;
            return Edge::Release;
        }
        if (force >= pressThreshold) {
            m_pressed = true;
            return Edge::Press;
        }
        return Edge::Neutral;
    }

private:
    std::optional<Clock::time_point> m_lastSample;
    bool m_pressed = false;
    bool m_awaitRelease = false;
};

} // namespace games

#endif
