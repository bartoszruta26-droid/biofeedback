#include "application/AcquisitionService.hpp"
#include "application/MeasurementService.hpp"
#include "measurement/MeasurementEngine.hpp"
#include "sensor/AcquisitionSerialDeviceAdapter.hpp"

#include "sensor/Hx711MeasurementInput.hpp"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cmath>
#include <iostream>
#include <memory>

int main() {
    // BF-RPI-C21: all flag combinations for the three canonical HX711 dimensions.
    for (const std::string unit : {"count", "kg", "N"}) {
        for (bool valid : {false, true}) {
            for (bool calibrated : {false, true}) {
                for (bool timestamp : {false, true}) {
                    sensor::SensorData fixture{};
                    fixture.value = -42;
                    fixture.calibratedValue = 250.0;
                    fixture.timestamp = 123;
                    fixture.isValid = valid;
                    fixture.hasCalibratedValue = calibrated;
                    fixture.hasTimestamp = timestamp;
                    const auto input = sensor::detail::makeHx711Input(fixture, "fixture", unit);
                    const double expected = unit == "count" ? -42.0 :
                        unit == "kg" ? 0.25 : 0.25 * 9.80665;
                    assert(input.unit == unit && input.source == "fixture");
                    assert(input.rawValue == -42 && std::abs(input.value - expected) < 1e-12);
                    assert(input.hasTimestamp == timestamp);
                    assert(input.deviceTimestampMs == (timestamp ? 123u : 0u));
                    assert(input.sensorValid == (valid && (unit == "count" || calibrated)));
                }
            }
        }
    }

    auto engine = std::make_shared<biofeedback::measurement::MeasurementEngine>();
    auto measurements = std::make_shared<biofeedback::application::MeasurementService>(engine);
    auto acquisition = std::make_shared<biofeedback::application::AcquisitionService>(measurements);

    sensor::SerialConfig config;
    config.portName = "/dev/this-port-must-not-exist";
    auto adapter = std::make_shared<sensor::AcquisitionSerialDeviceAdapter>(
        acquisition, "nano-hx711-1", config, "hx711", "g");

    sensor::SensorData data;
    data.timestamp = 1234;
    data.hasTimestamp = true;
    data.value = 4567;
    data.calibratedValue = 12.5;
    data.hasCalibratedValue = true;
    data.isValid = true;
    data.hasFrame = true;

    biofeedback::measurement::MeasurementSample output;
    // No active server session: the adapter must reject the sample.
    assert(!adapter->processSample(data, output));
    assert(measurements->history().empty());

    // A different device cannot inject into this session.
    std::string error;
    assert(acquisition->startSession(
        {"session-1", "patient-1", "another-device", "strength", false}, error));
    assert(!adapter->processSample(data, output));
    assert(measurements->history().empty());
    assert(acquisition->stopSession("session-1", error));

    // Only the device bound to the active server session is accepted.
    assert(acquisition->startSession(
        {"session-2", "patient-1", "nano-hx711-1", "strength", false}, error));
    assert(adapter->processSample(data, output));
    assert(output.sequence == 1);
    assert(output.isValid());
    assert(output.source == "hx711");
    assert(measurements->history().size() == 1);

    // BF-035: the server adapter shares the same grams-to-SI contract.
    const auto verifyUnit = [&](const std::string& requested, const std::string& canonical,
                                double expected, bool calibrated) {
        sensor::AcquisitionSerialDeviceAdapter configured(
            acquisition, "nano-hx711-1", config, "hx711-unit-test", requested);
        data.hasCalibratedValue = calibrated;
        data.calibratedValue = 1000.0;
        biofeedback::measurement::MeasurementSample converted;
        return configured.processSample(data, converted) && converted.isValid() &&
            converted.unit == canonical && converted.rawValue == 4567 &&
            std::abs(converted.value - expected) < 1e-9;
    };
    bool unitsOk = verifyUnit("g", "kg", 1.0, true) &&
        verifyUnit("kg", "kg", 1.0, true) &&
        verifyUnit("N", "N", 9.80665, true) &&
        verifyUnit("raw", "count", 4567.0, false);
    sensor::AcquisitionSerialDeviceAdapter incompatible(
        acquisition, "nano-hx711-1", config, "hx711-unit-test", "m");
    data.hasCalibratedValue = true;
    const auto beforeIncompatible = measurements->history().size();
    unitsOk = unitsOk && !incompatible.processSample(data, output) &&
        measurements->history().size() == beforeIncompatible;
    if (!unitsOk) {
        std::cerr << "BF-035: HX711 server unit conversion or dimension validation failed\n";
        return 1;
    }
    const auto beforeStop = measurements->history().size();

    // Closing the session closes the ingest gate.
    assert(acquisition->stopSession("session-2", error));
    assert(!adapter->processSample(data, output));
    assert(measurements->history().size() == beforeStop);

    adapter->disconnect();
    return 0;
}
