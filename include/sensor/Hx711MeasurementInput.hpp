#pragma once

#include "measurement/MeasurementEngine.hpp"
#include "measurement/Units.hpp"
#include "sensor/SerialCommunication.hpp"

namespace sensor::detail {

// The wire contract carries ADC counts or calibrated mass-equivalent grams.
// Normalize the requested display/output dimension once before attaching.
inline bool canonicalizeHx711Unit(std::string& unit) {
    std::string canonical;
    double multiplier = 1.0;
    if (!biofeedback::measurement::MeasurementEngine::normalizeUnit(
            unit, canonical, multiplier) ||
        (canonical != "count" && canonical != "kg" && canonical != "N"))
        return false;
    unit = std::move(canonical);
    return true;
}

inline biofeedback::measurement::MeasurementInput makeHx711Input(
    const SensorData& data, const std::string& source, const std::string& canonicalUnit) {
    biofeedback::measurement::MeasurementInput input;
    // Host monotonic ingress time remains independent of device time.
    input.deviceTimestampMs = data.hasTimestamp ? data.timestamp : 0;
    input.hasTimestamp = data.hasTimestamp;
    input.rawValue = data.value;
    input.unit = canonicalUnit;
    input.source = source;
    if (canonicalUnit == "count") {
        input.value = static_cast<double>(data.value);
        input.sensorValid = data.isValid;
    } else if (canonicalUnit == "kg" || canonicalUnit == "N") {
        // SensorData::calibratedValue is always grams, not the configured unit.
        // Divide before multiplying to avoid unnecessary intermediate overflow.
        input.value = data.calibratedValue / 1000.0;
        if (canonicalUnit == "N")
            input.value *= biofeedback::measurement::standardGravityMetersPerSecondSquared;
        input.sensorValid = data.isValid && data.hasCalibratedValue;
    } else {
        input.sensorValid = false;
    }
    return input;
}

} // namespace sensor::detail
