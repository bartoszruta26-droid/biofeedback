#ifndef TAB_DEBUGTAB_HPP
#define TAB_DEBUGTAB_HPP

#include <QWidget>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QTextEdit>
#include <QTextCursor>
#include <QGroupBox>
#include <QTimer>
#include <QDateTime>
#include <QVector>
#include <QQueue>
#include <QString>
#include <QFont>
#include <QScrollBar>
#include <QCheckBox>
#include <QComboBox>
#include <QColor>
#include <memory>
#include <mutex>
#include <deque>
#include <functional>
#include "sensor/SerialCommunication.hpp"
#include "core/DebugManager.hpp"

namespace tab {

/**
 * @class DebugTab
 * @brief Osobna zakładka do zbierania informacji debugowych w tle
 * 
 * DebugTab umożliwia:
 * - Podgląd danych z Arduino Nano z HX711 w czasie rzeczywistym
 * - Logowanie zdarzeń systemowych
 * - Monitorowanie połączenia szeregowego
 * - Historię wiadomości z możliwością filtrowania
 * - Eksport logów do pliku
 */
class DebugTab : public QWidget
{
    Q_OBJECT

public:
    explicit DebugTab(QWidget *parent = nullptr);
    ~DebugTab() override;

    /**
     * @brief Inicjalizuje terminal debugowania
     */
    void setupDebugTerminal();

    /**
     * @brief Dodaje wiadomość do terminala debugowania
     * @param message Treść wiadomości
     * @param type Typ wiadomości (INFO, ERROR, WARNING, DATA, SERIAL, ARDUINO)
     */
    void addDebugMessage(const QString& message, const QString& type = "INFO");

    /**
     * @brief Czyści terminal debugowania
     */
    void clearTerminal();

    /**
     * @brief Eksportuje logi do pliku tekstowego
     * @param filename Ścieżka do pliku
     * @return true jeśli eksport się powiódł
     */
    bool exportLogsToFile(const QString& filename);

    /**
     * @brief Ustawia połączenie szeregowe z Arduino
     * @param serial Połączenie szeregowe
     */
    void setSerialConnection(std::shared_ptr<sensor::SerialCommunication> serial);

    /**
     * @brief Sprawdza czy Arduino jest podłączone
     * @return true jeśli Arduino Nano z HX711 jest podłączone
     */
    bool isArduinoConnected() const;

    /**
     * @brief Zwraca liczbę wiadomości w logu
     */
    int getMessageCount() const;

    /**
     * @brief Ustawia maksymalną liczbę linii w terminalu
     */
    void setMaxLines(int maxLines);

    /**
     * @brief Rejestruje DebugTab w DebugManager jako odbiorcę wiadomości debugowych
     */
    void registerAsDebugReceiver();

signals:
    void arduinoDataReceived(const sensor::SensorData& data);
    void debugMessageAdded(const QString& message, const QString& type);
    void connectionStatusChanged(bool connected);

public slots:
    void onSensorDataReceived(const sensor::SensorData& data);
    void onConnectionStatusChanged(bool connected, const QString& message);

protected:
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;

private slots:
    void onClearButtonClicked();
    void onExportButtonClicked();
    void onAutoScrollToggled(bool checked);
    void onFilterTypeChanged(int index);

private:
    struct LogEntry { QString timestamp; QString type; QString message; };
    QQueue<LogEntry> m_logEntries;
    int m_visibleCount{0};
    QString m_messageFilter; // GUI-thread filter, not persisted or exported
    bool matchesFilter(const LogEntry& entry) const;
    bool matchesTextFilter(const LogEntry& entry) const;
    bool matchesTypeFilter(const LogEntry& entry, const QString& filter) const;
    void appendVisibleEntry(const LogEntry& entry);
    void appendVisibleEntry(QTextCursor& cursor, const LogEntry& entry);
    void removeFirstVisibleEntry();
    void updateLogControls();
    void rebuildFilteredView();
    void setupUI();
    void updateConnectionStatus(bool connected);
    void resetSensorSnapshot();
    void invalidateSerialBinding();
    QString formatMessageType(const QString& type) const;
    QColor getMessageColor(const QString& type) const;

    // Komponenty UI
    QVBoxLayout* m_mainLayout;
    QHBoxLayout* m_controlLayout;
    
    QPushButton* m_btnClear;
    QPushButton* m_btnExport;
    QCheckBox* m_chkAutoScroll;
    QLabel* m_lblConnectionStatus;
    QLabel* m_lblMessageCount;
    
    QTextEdit* m_debugTerminal;
    
    QGroupBox* m_filterBox;
    QHBoxLayout* m_filterLayout;
    QLabel* m_lblFilter;
    QComboBox* m_filterCombo;
    
    QGroupBox* m_arduinoStatusBox;
    QVBoxLayout* m_arduinoStatusLayout;
    QLabel* m_lblPortName;
    QLabel* m_lblBaudRate;
    QLabel* m_lblLastDataTime;
    QLabel* m_lblRawValue;
    QLabel* m_lblCalibratedValue;
    
    // Dane
    // The serial service copies callbacks before invoking them. This gate
    // invalidates even those copies and protects the widget's lifetime.
    struct SerialBinding {
        std::mutex mutex;
        DebugTab* owner{nullptr};
    };
    std::shared_ptr<SerialBinding> m_serialBinding;
    std::shared_ptr<sensor::SerialCommunication> m_serialPort;
    sensor::SerialCommunication::CallbackToken m_dataCallbackToken = 0;
    sensor::SerialCommunication::CallbackToken m_connectionCallbackToken = 0;
    sensor::SensorData m_lastSensorData;
    bool m_hasArduinoConnection;
    bool m_autoScroll;
    int m_maxLines;
    int m_messageCount;
    
    QString m_currentPort;
    int m_baudRate;
    QDateTime m_lastDataTime;
    QTimer* m_sensorUiTimer{nullptr};
    sensor::SensorData m_pendingSensorData;
    QDateTime m_pendingSensorArrival; // guarded by m_sensorSnapshotMutex
    std::mutex m_sensorSnapshotMutex;

    struct PendingLogMessage { QString message; QString type; };
    std::deque<PendingLogMessage> m_pendingMessages;
    std::mutex m_pendingMessageMutex;
    bool m_messageDrainScheduled{false};
    quint64 m_pendingMessageEpoch{0}; // guarded by m_pendingMessageMutex
    void drainPendingMessages();
    std::mutex m_messageMutex;
};

} // namespace tab

#endif // TAB_DEBUGTAB_HPP
