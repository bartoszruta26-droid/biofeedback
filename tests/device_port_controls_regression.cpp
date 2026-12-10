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
    refresh(ports, {"port-b", "port-c"}, choose, empty);
    assert(ports.currentData().toString() == "port-b");
    refresh(ports, {"port-c"}, choose, empty);
    apply(ports, scan, connect, true, false);
    assert(ports.currentData().toString().isEmpty() && !connect.isEnabled());
    apply(ports, scan, connect, true, true);
    assert(!ports.isEnabled() && !scan.isEnabled() && connect.isEnabled());
    apply(ports, scan, connect, false, false);
    assert(!ports.isEnabled() && !scan.isEnabled() && !connect.isEnabled());
}
