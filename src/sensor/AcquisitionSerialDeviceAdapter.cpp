#include "sensor/AcquisitionSerialDeviceAdapter.hpp"
#include "sensor/Hx711MeasurementInput.hpp"

#include <atomic>
#include <utility>

namespace sensor {

// SerialCommunication snapshots callbacks before invoking them. A snapshot
// can outlive removal, so its work must not depend on the adapter's lifetime.
struct AcquisitionSerialDeviceAdapter::Receiver {
    std::shared_ptr<biofeedback::application::AcquisitionService> acquisition;
    std::string deviceId;
    std::string source;
    std::string unit;
    std::atomic<bool> reading{false};

    bool submit(const SensorData& data, biofeedback::measurement::MeasurementSample& output) const {
        if (!data.hasFrame) {
            output = {};
            return false;
        }
        return acquisition->ingest(deviceId, detail::makeHx711Input(data, source, unit), output);
    }
};

AcquisitionSerialDeviceAdapter::AcquisitionSerialDeviceAdapter(
    std::shared_ptr<biofeedback::application::AcquisitionService> acquisition,
    std::string deviceId,
    SerialConfig config,
    std::string source,
    std::string unit)
    : m_config(std::move(config)) {
    if (!acquisition || deviceId.empty() || source.empty() ||
        !detail::canonicalizeHx711Unit(unit)) return;
    auto receiver = std::make_shared<Receiver>();
    receiver->acquisition = std::move(acquisition);
    receiver->deviceId = std::move(deviceId);
    receiver->source = std::move(source);
    receiver->unit = std::move(unit);
    m_dataToken = m_serial.addDataCallback([weak = std::weak_ptr<Receiver>(receiver)](const SensorData& data) {
        const auto target = weak.lock();
        if (!target || !target->reading.load(std::memory_order_acquire)) return;
        biofeedback::measurement::MeasurementSample ignored;
        (void)target->submit(data, ignored);
    });
    if (m_dataToken != 0) m_receiver = std::move(receiver);
}

AcquisitionSerialDeviceAdapter::~AcquisitionSerialDeviceAdapter() {
    disconnect();
    if (m_dataToken != 0) m_serial.removeDataCallback(m_dataToken);
}

bool AcquisitionSerialDeviceAdapter::connect(std::string& error) {
    if (!m_receiver) {
        error = "INVALID_SERIAL_ACQUISITION_ADAPTER";
        return false;
    }
    if (m_serial.isConnected()) {
        error.clear();
        return true;
    }
    if (!m_serial.connect(m_config)) {
        error = m_serial.getLastError();
        if (error.empty()) error = "SERIAL_CONNECTION_FAILED";
        return false;
    }
    m_receiver->reading.store(true, std::memory_order_release);
    m_serial.startAsyncReading();
    error.clear();
    return true;
}

void AcquisitionSerialDeviceAdapter::disconnect() noexcept {
    if (m_receiver) m_receiver->reading.store(false, std::memory_order_release);
    m_serial.stopAsyncReading();
    m_serial.disconnect();
}

bool AcquisitionSerialDeviceAdapter::isConnected() const noexcept {
    return m_serial.isConnected();
}

bool AcquisitionSerialDeviceAdapter::processSample(
    const SensorData& data,
    biofeedback::measurement::MeasurementSample& output) {
    if (!m_receiver) {
        output = {};
        return false;
    }
    return m_receiver->submit(data, output);
}

} // namespace sensor
