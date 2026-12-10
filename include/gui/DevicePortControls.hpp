#pragma once
#include <QComboBox>
#include <QPushButton>
#include <QSignalBlocker>
#include <QStringList>
#include <QTimer>

namespace gui::devicecontrols {

inline QStringList availablePorts(const QComboBox& combo)
{
    QStringList ports;
    for (int i = 0; i < combo.count(); ++i) {
        const QString value = combo.itemData(i).toString();
        if (!value.isEmpty()) ports.append(value);
    }
    return ports;
}

// A blank choice is intentional: discovering a new device or losing a port
// must not silently select a different instrument. Preserve a surviving choice.
inline void refresh(QComboBox& combo, QStringList ports,
                    const QString& chooseLabel, const QString& emptyLabel)
{
    ports.removeAll(QString());
    ports.removeDuplicates();
    ports.sort();
    if (combo.count() > 0 && availablePorts(combo) == ports) return;
    const QString selected = combo.currentData().toString();
    const QSignalBlocker blocker(&combo);
    combo.clear();
    combo.addItem(ports.isEmpty() ? emptyLabel : chooseLabel, QString());
    for (const auto& port : ports) combo.addItem(port, port);
    const int index = selected.isEmpty() ? 0 : combo.findData(selected);
    combo.setCurrentIndex(index < 0 ? 0 : index);
}

// Automatic discovery is useful only when the serial service can connect.
inline void syncDiscoveryTimer(QTimer& timer, bool enabled,
                               bool serviceAvailable, bool connected)
{
    const bool shouldScan = enabled && serviceAvailable && !connected;
    if (shouldScan && !timer.isActive()) timer.start();
    else if (!shouldScan && timer.isActive()) timer.stop();
}

inline void apply(QComboBox& combo, QPushButton& scan, QPushButton& connect,
                  bool serviceAvailable, bool connected)
{
    combo.setEnabled(serviceAvailable && !connected && !availablePorts(combo).isEmpty());
    scan.setEnabled(serviceAvailable && !connected);
    // Disconnect must remain reachable even when the selected port vanished.
    connect.setEnabled(serviceAvailable && (connected || !combo.currentData().toString().isEmpty()));
}

} // namespace gui::devicecontrols
