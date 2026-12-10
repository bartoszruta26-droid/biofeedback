#include "gui/DevicePortControls.hpp"
#include <QApplication>
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    using namespace gui::devicecontrols;
    QComboBox ports;
    QPushButton scan, connect;
    const QString choose = QStringLiteral("Choose port"), empty = QStringLiteral("No ports");

    QTimer discovery;
    discovery.setInterval(2000);
    // Exhaustively check preferences, service availability and connection.
    for (bool enabled : {false, true}) {
        for (bool available : {false, true}) {
            for (bool connected : {false, true}) {
                for (bool initiallyActive : {false, true}) {
                    if (initiallyActive) discovery.start();
                    else discovery.stop();
                    syncDiscoveryTimer(discovery, enabled, available, connected);
                    assert(discovery.isActive() == (enabled && available && !connected));
                    assert(discovery.interval() == 2000);
                }
            }
        }
    }
    syncDiscoveryTimer(discovery, true, true, false);
    assert(discovery.isActive());
    syncDiscoveryTimer(discovery, true, true, true);
    assert(!discovery.isActive());
    syncDiscoveryTimer(discovery, true, true, false);
    assert(discovery.isActive());
    syncDiscoveryTimer(discovery, false, true, true);
    syncDiscoveryTimer(discovery, false, true, false);
    assert(!discovery.isActive());
    refresh(ports, {}, choose, empty);
    apply(ports, scan, connect, true, false);
    assert(ports.count() == 1 && !ports.isEnabled() && scan.isEnabled() && !connect.isEnabled());
    refresh(ports, {"port-b", "port-a", "port-b", ""}, choose, empty);
    apply(ports, scan, connect, true, false);
    assert(availablePorts(ports) == QStringList({"port-a", "port-b"}));
    assert(ports.isEnabled() && !connect.isEnabled());
    ports.setCurrentIndex(ports.findData("port-b"));
    apply(ports, scan, connect, true, false);
    assert(connect.isEnabled());
    // Updated labels must be reflected even if discovery returns the same ports.
    // Keep the selected instrument and avoid rebuilding its model.
    int selectionChanges = 0;
    const auto signal = QObject::connect(&ports, QOverload<int>::of(&QComboBox::currentIndexChanged),
        [&](int) { ++selectionChanges; });
    refresh(ports, {"port-b", "port-a", "port-a"}, choose, empty);
    assert(selectionChanges == 0 && ports.currentData().toString() == "port-b");
    refresh(ports, {"port-a", "port-b"}, QStringLiteral("Select instrument"), empty);
    assert(selectionChanges == 0);
    QObject::disconnect(signal);
    assert(ports.itemText(0) == QStringLiteral("Select instrument"));
    assert(ports.currentData().toString() == "port-b");
    // A view reset can temporarily remove its current index. Repeated
    // discovery restores the explicit placeholder, never an instrument.
    ports.setCurrentIndex(-1);
    selectionChanges = 0;
    const auto resetSignal = QObject::connect(&ports, QOverload<int>::of(&QComboBox::currentIndexChanged),
        [&](int) { ++selectionChanges; });
    refresh(ports, {"port-a", "port-b"}, choose, empty);
    apply(ports, scan, connect, true, false);
    assert(ports.currentIndex() == 0 && ports.currentData().toString().isEmpty());
    assert(!connect.isEnabled() && selectionChanges == 0);
    QObject::disconnect(resetSignal);
    ports.setCurrentIndex(ports.findData("port-b"));
    refresh(ports, {"port-b", "port-c"}, choose, empty);
    assert(ports.currentData().toString() == "port-b");
    refresh(ports, {"port-c"}, choose, empty);
    apply(ports, scan, connect, true, false);
    assert(ports.currentData().toString().isEmpty() && !connect.isEnabled());
    // Empty discovery also needs a fresh translated/status placeholder.
    refresh(ports, {}, choose, empty);
    refresh(ports, {}, choose, QStringLiteral("No instruments detected"));
    assert(ports.count() == 1 && ports.itemText(0) == QStringLiteral("No instruments detected"));
    ports.setCurrentIndex(-1);
    refresh(ports, {}, choose, empty);
    assert(ports.currentIndex() == 0 && ports.itemText(0) == empty);
    assert(ports.currentData().toString().isEmpty());
    apply(ports, scan, connect, true, true);
    assert(!ports.isEnabled() && !scan.isEnabled() && connect.isEnabled());
    apply(ports, scan, connect, false, false);
    assert(!ports.isEnabled() && !scan.isEnabled() && !connect.isEnabled());
}
