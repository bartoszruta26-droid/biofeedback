#pragma once
#include "measurement/MeasurementEngine.hpp"
#include "sensor/SerialProtocolConfig.hpp"
#include <cmath>
#include <cstdint>
#include <optional>

namespace tui {
// Same force interpretation for display, archive and repetition detection.
inline std::optional<double> forceInNewtons(const biofeedback::measurement::MeasurementSample& sample) {
    if (!sample.isValid() || sample.unit != "kg") return std::nullopt;
    const double force = sample.value * 9.80665;
    if (!std::isfinite(force) || force < 0.0) return std::nullopt;
    return force;
}
// Presentation freshness uses the existing transport timeout, not a clinical threshold.
inline bool isCurrentSample(const biofeedback::measurement::MeasurementSample& sample,
                            bool connected, std::uint64_t nowNs) {
    return connected && sample.ingestMonotonicNs != 0 &&
           nowNs >= sample.ingestMonotonicNs &&
           nowNs - sample.ingestMonotonicNs <=
               static_cast<std::uint64_t>(sensor::protocol::DefaultTimeoutMs) * 1000000ULL;
}
}
