#pragma once

#include <cstdint>

namespace games {

// Host-side engineering freshness policy. Not a clinical safety threshold.
// GUI-thread owner; caller supplies one monotonic clock domain.
class GameSignalWatchdog final {
public:
    enum class Decision { Ignore, Accept, Pause };
    static constexpr std::uint64_t MaximumAgeNs = 250000000ULL;

    void begin(std::uint64_t nowNs) noexcept {
        m_active = true;
        m_startedNs = m_latestNs = nowNs;
    }
    void clear() noexcept {
        m_active = false;
        m_startedNs = m_latestNs = 0;
    }
    bool expired(std::uint64_t nowNs) const noexcept {
        return m_active &&
            (nowNs < m_latestNs || nowNs - m_latestNs >= MaximumAgeNs);
    }
    int remainingMs(std::uint64_t nowNs) const noexcept {
        if (!m_active || expired(nowNs)) return 0;
        const auto remaining = MaximumAgeNs - (nowNs - m_latestNs);
        return static_cast<int>((remaining + 999999ULL) / 1000000ULL);
    }
    Decision accept(std::uint64_t arrivalNs, std::uint64_t nowNs, bool valid) noexcept {
        if (!m_active) return Decision::Ignore;
        if (expired(nowNs)) return Decision::Pause;
        // A callback from before this game or older than the last accepted
        // sample cannot control it, nor refresh its watchdog.
        if (arrivalNs != 0 && (arrivalNs < m_startedNs || arrivalNs < m_latestNs))
            return Decision::Ignore;
        if (!valid || arrivalNs == 0 || arrivalNs > nowNs ||
            nowNs - arrivalNs >= MaximumAgeNs) return Decision::Pause;
        m_latestNs = arrivalNs;
        return Decision::Accept;
    }

private:
    bool m_active{false};
    std::uint64_t m_startedNs{0};
    std::uint64_t m_latestNs{0};
};

} // namespace games
