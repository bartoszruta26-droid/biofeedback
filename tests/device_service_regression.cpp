#include "application/ApplicationServices.hpp"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <memory>
#include <string>
#include <functional>
#include <stdexcept>
#include <vector>
using namespace biofeedback::application;
class FakeDevice final : public DeviceAdapter {
public:
    bool connect(std::string& error) override {
        if (fail) { error = "synthetic failure"; return false; }
        connected = true;
        if (throwOnConnect) throw std::runtime_error("synthetic adapter exception");
        return true;
    }
    void disconnect() noexcept override {
        connected = false;
        if (onDisconnect) onDisconnect();
    }
    bool isConnected() const noexcept override { return connected; }
    bool connected{false}, fail{false}, throwOnConnect{false};
    std::function<void()> onDisconnect;
};
int main() {
    ApplicationServices services;
    auto adapter = std::make_shared<FakeDevice>();
    DeviceDescriptor descriptor{"sensor-01", "Czujnik siły", "serial"};
    int events = 0;
    const auto token = services.devices().subscribe([&events](const DeviceDescriptor&) { ++events; });
    assert(token != 0);
    assert(services.devices().registerDevice(descriptor, adapter));
    assert(!services.devices().registerDevice(descriptor, adapter));
    assert(services.devices().connectDevice("sensor-01"));
    DeviceDescriptor current;
    assert(services.devices().device("sensor-01", current));
    assert(current.state == DeviceState::Connected);
    assert(events >= 2);
    assert(services.devices().disconnectDevice("sensor-01"));
    assert(services.devices().unregisterDevice("sensor-01"));
    services.devices().unsubscribe(token);
    auto failing = std::make_shared<FakeDevice>(); failing->fail = true;
    descriptor.id = "sensor-02";
    assert(services.devices().registerDevice(descriptor, failing));
    assert(!services.devices().connectDevice("sensor-02"));
    assert(services.devices().device("sensor-02", current));
    assert(current.state == DeviceState::Error && current.lastError == "synthetic failure");
    // The Connecting event is published before adapter I/O. Reentrant
    // callbacks must not unregister/replace the entry during that interval.
    auto guarded = std::make_shared<FakeDevice>();
    descriptor.id = "sensor-03";
    assert(services.devices().registerDevice(descriptor, guarded));
    bool connectingObserved = false;
    const auto guardToken = services.devices().subscribe([&](const DeviceDescriptor& event) {
        if (event.id != "sensor-03" || event.state != DeviceState::Connecting) return;
        connectingObserved = true;
        assert(!services.devices().unregisterDevice(event.id));
        assert(!services.devices().registerDevice(descriptor, std::make_shared<FakeDevice>()));
        assert(!services.devices().connectDevice(event.id));
        assert(!services.devices().disconnectDevice(event.id));
    });
    assert(services.devices().connectDevice(descriptor.id));
    assert(connectingObserved);
    services.devices().unsubscribe(guardToken);
    bool disconnectObserved = false;
    guarded->onDisconnect = [&] {
        disconnectObserved = true;
        assert(!services.devices().unregisterDevice(descriptor.id));
        assert(!services.devices().connectDevice(descriptor.id));
        assert(!services.devices().disconnectDevice(descriptor.id));
    };
    assert(services.devices().disconnectDevice(descriptor.id));
    assert(disconnectObserved);
    assert(services.devices().device(descriptor.id, current));
    assert(current.state == DeviceState::Disconnected);
    guarded->onDisconnect = {};
    assert(services.devices().unregisterDevice(descriptor.id));

    // An exception after partial connection must clean up and permit retry.
    auto throwing = std::make_shared<FakeDevice>();
    throwing->throwOnConnect = true;
    descriptor.id = "sensor-04";
    assert(services.devices().registerDevice(descriptor, throwing));
    std::vector<DeviceDescriptor> recoveryEvents;
    const auto recoveryToken = services.devices().subscribe([&](const DeviceDescriptor& event) {
        if (event.id == descriptor.id) recoveryEvents.push_back(event);
    });
    assert(recoveryToken != 0);
    assert(!services.devices().connectDevice(descriptor.id));
    assert(!throwing->isConnected());
    assert(services.devices().device(descriptor.id, current));
    assert(current.state == DeviceState::Error);
    assert(current.lastError == "Nie udało się połączyć z urządzeniem.");
    assert(recoveryEvents.size() == 2);
    assert(recoveryEvents[0].state == DeviceState::Connecting && recoveryEvents[0].lastError.empty());
    assert(recoveryEvents[1].state == DeviceState::Error && recoveryEvents[1].lastError == current.lastError);
    throwing->throwOnConnect = false;
    assert(services.devices().connectDevice(descriptor.id));
    assert(services.devices().disconnectDevice(descriptor.id));
    assert(recoveryEvents.size() == 5);
    assert(recoveryEvents[2].state == DeviceState::Connecting && recoveryEvents[2].lastError.empty());
    assert(recoveryEvents[3].state == DeviceState::Connected && recoveryEvents[3].lastError.empty());
    assert(recoveryEvents[4].state == DeviceState::Disconnected && recoveryEvents[4].lastError.empty());
    services.devices().unsubscribe(recoveryToken);
    assert(services.devices().unregisterDevice(descriptor.id));

    auto& measurements = services.measurements();
    biofeedback::measurement::MeasurementInput input;
    input.hasTimestamp = true; input.deviceTimestampMs = 0; input.rawValue = 42;
    input.value = 4.2; input.sensorValid = true; input.unit = "N"; input.source = "sensor-01";
    biofeedback::measurement::MeasurementSample sample;
    assert(!measurements.ingest(input, sample));
    measurements.start();
    assert(measurements.ingest(input, sample) && sample.isValid() && sample.sequence == 1);
    assert(measurements.history().size() == 1);
    measurements.stop();
    assert(!measurements.ingest(input, sample));
    return 0;
}
