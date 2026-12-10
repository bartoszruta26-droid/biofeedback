#pragma once
#include <algorithm>
#include <chrono>

namespace tui {
// Monotonic, pause-aware countdown. The operator-visible seconds round up.
class RestCountdown {
public:
    using Clock = std::chrono::steady_clock;
    using TimePoint = Clock::time_point;
    void reset() noexcept { remaining_ = Clock::duration::zero(); running_ = false; }
    void start(int seconds, TimePoint now) noexcept {
        remaining_ = std::chrono::seconds(std::max(0, seconds));
        last_ = now;
        running_ = remaining_ > Clock::duration::zero();
    }
    void update(TimePoint now) noexcept {
        if (!running_ || now <= last_) return;
        const auto elapsed = now - last_;
        remaining_ -= std::min(remaining_, elapsed);
        last_ = now;
        if (remaining_ == Clock::duration::zero()) running_ = false;
    }
    void pause(TimePoint now) noexcept { update(now); running_ = false; }
    void resume(TimePoint now) noexcept {
        // Repeated resume must not discard elapsed running time.
        if (running_) return;
        last_ = now;
        running_ = remaining_ > Clock::duration::zero();
    }
    int remainingSeconds() const noexcept {
        return static_cast<int>(std::chrono::ceil<std::chrono::seconds>(remaining_).count());
    }
private:
    Clock::duration remaining_{};
    TimePoint last_{};
    bool running_ = false;
};
}
