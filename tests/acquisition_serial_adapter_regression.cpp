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
#include <limits>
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

    // The adapter and the common SI function must use identical rounding,
    // including signed zero and tiny finite values.
    for (double grams : {0.0, -0.0, 123.456, -123.456,
                         std::numeric_limits<double>::max(),
                         -std::numeric_limits<double>::max(),
                         std::numeric_limits<double>::min() / 4.0}) {
        sensor::SensorData fixture{};
        fixture.isValid = true;
        fixture.hasCalibratedValue = true;
        fixture.calibratedValue = grams;
        const auto input = sensor::detail::makeHx711Input(fixture, "synthetic", "N");
        const auto expected = biofeedback::measurement::gramsToNewtons(grams);
        assert(input.sensorValid && input.value == expected);
        assert(std::signbit(input.value) == std::signbit(expected));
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

    // Reuse a real successful result to catch stale values on early return.
    const auto previous = output;
    int notifications = 0;
    const auto subscription = measurements->subscribe(
        [&](const auto&) { ++notifications; });
    const auto reject = [&](sensor::AcquisitionSerialDeviceAdapter& candidate,
                            const sensor::SensorData& sample) {
        output = previous;
        assert(!candidate.processSample(sample, output));
        assert(!output.isValid() && output.sequence == 0);
        assert(output.source.empty() && output.unit.empty());
        assert(output.deviceTimestampMs == 0 && output.timestampUnixMs == 0);
        assert(output.ingestMonotonicNs == 0 && output.rawValue == 0 && output.value == 0);
        assert(measurements->history().size() == 1 && notifications == 0);
    };
    auto missing = data;
    missing.hasFrame = false;
    reject(*adapter, missing);
    const auto invalid = [&](std::shared_ptr<biofeedback::application::AcquisitionService> service,
                             const std::string& id, const std::string& source, const std::string& unit) {
        sensor::AcquisitionSerialDeviceAdapter candidate(service, id, config, source, unit);
        std::string reason = "prior error";
        assert(!candidate.connect(reason));
        assert(reason == "INVALID_SERIAL_ACQUISITION_ADAPTER");
        reject(candidate, data);
    };
    invalid(nullptr, "nano-hx711-1", "hx711", "g");
    invalid(acquisition, "", "hx711", "g");
    invalid(acquisition, "nano-hx711-1", "", "g");
    invalid(acquisition, "nano-hx711-1", "hx711", "m");

    // A present frame with a quality issue is still an admitted observation.
    auto uncalibrated = data;
    uncalibrated.hasCalibratedValue = false;
    assert(adapter->processSample(uncalibrated, output));
    assert(output.sequence == 2 && output.quality == biofeedback::measurement::Quality::SensorRejected);
    auto untimed = data;
    untimed.hasTimestamp = false;
    assert(adapter->processSample(untimed, output));
    assert(output.sequence == 3 && output.quality == biofeedback::measurement::Quality::MissingTimestamp);
    assert(output.deviceTimestampMs == 0);
    assert(adapter->processSample(data, output));
    assert(output.sequence == 4 && output.isValid() && output.rawValue == data.value);
    assert(measurements->history().size() == 4 && notifications == 3);
    measurements->unsubscribe(subscription);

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
    // Closing a transport must not stop another adapter's session. Manual
    // input remains available without a physical serial connection.
    const auto priorSize = measurements->history().size();
    {
        sensor::AcquisitionSerialDeviceAdapter transient(
            acquisition, "nano-hx711-1", config, "secondary", "newtons");
        transient.disconnect();
        transient.disconnect();
        assert(!transient.isConnected());
        assert(transient.processSample(data, output));
        assert(output.source == "secondary" && output.unit == "N");
        assert(output.sequence == priorSize + 1);
    }
    assert(measurements->isRunning());
    assert(adapter->processSample(data, output));
    assert(output.sequence == priorSize + 2 && output.source == "hx711" && output.unit == "kg");
    assert(measurements->history().size() == priorSize + 2);

    // Registration ownership ends with the adapter, even without connect.
    std::weak_ptr<biofeedback::application::AcquisitionService> lifetime;
    {
        auto isolated = std::make_shared<biofeedback::application::AcquisitionService>(measurements);
        lifetime = isolated;
        sensor::AcquisitionSerialDeviceAdapter temporary(
            isolated, "standalone", config, "fixture", "count");
        isolated.reset();
        assert(!lifetime.expired());
    }
    assert(lifetime.expired());

    const auto beforeStop = measurements->history().size();

    // Closing the session closes the ingest gate.
    assert(acquisition->stopSession("session-2", error));
    assert(!adapter->processSample(data, output));
    assert(measurements->history().size() == beforeStop);

    adapter->disconnect();
    return 0;
}
