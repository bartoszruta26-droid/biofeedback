#pragma once

#include "application/AcquisitionService.hpp"
#include "application/DeviceService.hpp"
#include "sensor/SerialCommunication.hpp"

#include <memory>
#include <string>

namespace sensor {

// Server-side USB/UART adapter. All accepted samples pass through the active
// server-owned AcquisitionService session; no direct MeasurementEngine path.
class AcquisitionSerialDeviceAdapter final : public biofeedback::application::DeviceAdapter {
public:
    AcquisitionSerialDeviceAdapter(std::shared_ptr<biofeedback::application::AcquisitionService> acquisition,
                                   std::string deviceId,
                                   SerialConfig config,
                                   std::string source,
                                   std::string unit);
    ~AcquisitionSerialDeviceAdapter() override;

    AcquisitionSerialDeviceAdapter(const AcquisitionSerialDeviceAdapter&) = delete;
    AcquisitionSerialDeviceAdapter& operator=(const AcquisitionSerialDeviceAdapter&) = delete;

    // Success clears error, including an already open connection.
    bool connect(std::string& error) override;
    void disconnect() noexcept override;
    bool isConnected() const noexcept override;

    // Manual input is independent of the transport connection.
    // False clears output. True indicates admission, including frames with
    // invalid measurement quality. Check output.isValid() before use.
    bool processSample(const SensorData& data,
                       biofeedback::measurement::MeasurementSample& output);

private:
    SerialCommunication m_serial;
    struct Receiver;
    std::shared_ptr<Receiver> m_receiver;
    SerialConfig m_config;
    SerialCommunication::CallbackToken m_dataToken{0};
};

} // namespace sensor
