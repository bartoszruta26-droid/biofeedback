#include "tab/DebugTab.hpp"
#include "gui/NavigationStyle.hpp"
#include "core/DebugManager.hpp"
#include "sensor/SerialCommunication.hpp"
#include <QFileDialog>
#include <QTextStream>
#include <QDateTime>
#include <QFont>
#include <QScrollBar>
#include <QMessageBox>
#include <QMetaObject>
#include <QSaveFile>
#include <QSettings>
#include <QTextCursor>
#include <QLineEdit>
#include <QKeySequence>
#include <QShortcut>
#include <QTextCharFormat>
#include <limits>
#include <utility>
#include <QThread>
#include <QShowEvent>
#include <QHideEvent>
#include <iostream>
#include <mutex>

namespace tab {

DebugTab::DebugTab(QWidget *parent)
    : QWidget(parent)
    , m_mainLayout(nullptr)
    , m_controlLayout(nullptr)
    , m_btnClear(nullptr)
    , m_btnExport(nullptr)
    , m_chkAutoScroll(nullptr)
    , m_lblConnectionStatus(nullptr)
    , m_lblMessageCount(nullptr)
    , m_debugTerminal(nullptr)
    , m_filterBox(nullptr)
    , m_filterLayout(nullptr)
    , m_lblFilter(nullptr)
    , m_filterCombo(nullptr)
    , m_arduinoStatusBox(nullptr)
    , m_arduinoStatusLayout(nullptr)
    , m_lblPortName(nullptr)
    , m_lblBaudRate(nullptr)
    , m_lblLastDataTime(nullptr)
    , m_lblRawValue(nullptr)
    , m_lblCalibratedValue(nullptr)
    , m_serialPort(nullptr)
    , m_hasArduinoConnection(false)
    , m_autoScroll(true)
    , m_maxLines(1000)
    , m_messageCount(0)
    , m_baudRate(9600)
{
    setupUI();
    setupDebugTerminal();
    registerAsDebugReceiver();
}

DebugTab::~DebugTab()
{
    invalidateSerialBinding();
    if (m_serialPort) {
        m_serialPort->removeDataCallback(m_dataCallbackToken);
        m_serialPort->removeConnectionCallback(m_connectionCallbackToken);
        m_dataCallbackToken = 0;
        m_connectionCallbackToken = 0;
    }
    core::DebugManager::instance().unregisterDebugCallback();
}

void DebugTab::setupUI()
{
    m_mainLayout = new QVBoxLayout(this);
    m_mainLayout->setSpacing(10);
    m_mainLayout->setContentsMargins(10, 10, 10, 10);
    
    // ============================================
    // Panel kontrolny (góra)
    // ============================================
    m_controlLayout = new QHBoxLayout();
    
    m_btnClear = new QPushButton(tr("Wyczyść logi"), this);
    m_btnClear->setObjectName(QStringLiteral("diagnosticClear"));
    gui::navigation::configureButton(*m_btnClear, gui::navigation::ButtonRole::Destructive,
        QStringLiteral("edit-clear"), QStyle::SP_DialogResetButton);
    m_btnClear->setToolTip(tr("Usuń wszystkie wiadomości z bieżącej historii diagnostycznej, także ukryte przez filtr"));
    m_btnClear->setAccessibleDescription(m_btnClear->toolTip());
    m_btnClear->setMaximumWidth(120);
    connect(m_btnClear, &QPushButton::clicked, this, &DebugTab::onClearButtonClicked);
    
    m_btnExport = new QPushButton(tr("Eksportuj widok…"), this);
    m_btnExport->setObjectName(QStringLiteral("diagnosticExport"));
    gui::navigation::configureButton(*m_btnExport, gui::navigation::ButtonRole::Secondary,
        QStringLiteral("document-save"), QStyle::SP_DialogSaveButton);
    m_btnExport->setToolTip(tr("Zapisz tylko wiadomości widoczne po zastosowaniu filtra"));
    m_btnExport->setAccessibleDescription(m_btnExport->toolTip());
    m_btnExport->setMaximumWidth(150);
    connect(m_btnExport, &QPushButton::clicked, this, &DebugTab::onExportButtonClicked);
    
    m_chkAutoScroll = new QCheckBox(tr("Przewijaj automatycznie"), this);
    m_chkAutoScroll->setObjectName(QStringLiteral("diagnosticAutoScroll"));
    const auto autoScrollDescription = tr("Przewija widok do końca listy widocznych wpisów. "
                                          "Nie zmienia filtrowania ani zapisywania logów.");
    m_chkAutoScroll->setToolTip(autoScrollDescription);
    m_chkAutoScroll->setAccessibleDescription(autoScrollDescription);
    {
        QSettings settings(QSettings::IniFormat, QSettings::UserScope,
                           QStringLiteral("Biofeedback"), QStringLiteral("DebugTab"));
        settings.setFallbacksEnabled(false);
        m_autoScroll = settings.value(QStringLiteral("view/autoScroll"), true).toBool();
    }
    m_chkAutoScroll->setChecked(m_autoScroll);
    connect(m_chkAutoScroll, &QCheckBox::toggled, this, &DebugTab::onAutoScrollToggled);
    
    m_lblConnectionStatus = new QLabel(tr("Rozłączono"), this);
    gui::navigation::setConnectionState(*m_lblConnectionStatus, false);
    
    m_lblMessageCount = new QLabel(tr("Widoczne: 0 / 0"), this);
    const auto messageCountDescription = tr("Pierwsza liczba to wpisy widoczne po filtrowaniu, "
                                            "druga to wszystkie wpisy w bieżącej historii.");
    m_lblMessageCount->setToolTip(messageCountDescription);
    m_lblMessageCount->setAccessibleDescription(messageCountDescription);
    m_lblMessageCount->setObjectName(QStringLiteral("diagnosticMessageCount"));
    
    m_controlLayout->addWidget(m_btnClear);
    m_controlLayout->addWidget(m_btnExport);
    m_controlLayout->addStretch();
    m_controlLayout->addWidget(m_lblConnectionStatus);
    m_controlLayout->addWidget(m_lblMessageCount);
    
    m_mainLayout->addLayout(m_controlLayout);
    
    // ============================================
    // Filtr wiadomości
    // ============================================
    m_filterBox = new QGroupBox(tr("Ustawienia widoku logów"), this);
    m_filterLayout = new QHBoxLayout();
    
    m_lblFilter = new QLabel(tr("&Filtr wpisów:"), this);
    m_filterCombo = new QComboBox(this);
    m_filterCombo->setObjectName(QStringLiteral("diagnosticFilter"));
    m_filterCombo->setAccessibleDescription(tr("Zawęża widok do wybranego typu wiadomości. Nie usuwa ukrytych wpisów."));
    m_lblFilter->setBuddy(m_filterCombo);
    m_filterCombo->addItem(tr("Wszystkie"), "ALL");
    m_filterCombo->addItem(tr("Informacje (INFO)"), "INFO");
    m_filterCombo->addItem(tr("Błędy (ERROR)"), "ERROR");
    m_filterCombo->addItem(tr("Ostrzeżenia (WARNING)"), "WARNING");
    m_filterCombo->addItem(tr("Dane (DATA)"), "DATA");
    m_filterCombo->addItem(tr("Port szeregowy (SERIAL)"), "SERIAL");
    m_filterCombo->addItem(tr("Arduino (ARDUINO)"), "ARDUINO");
    m_filterCombo->addItem(tr("Debugowanie (DEBUG)"), "DEBUG");
    m_filterCombo->addItem(tr("Szczegóły (VERBOSE)"), "VERBOSE");
    m_filterCombo->addItem(tr("Błędy krytyczne (CRITICAL)"), "CRITICAL");
    m_filterCombo->addItem(tr("Inne"), "OTHER");
    
    connect(m_filterCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), 
            this, &DebugTab::onFilterTypeChanged);
    
    m_filterLayout->addWidget(m_lblFilter);
    m_filterLayout->addWidget(m_filterCombo);
    auto* textFilter = new QLineEdit(this);
    textFilter->setObjectName(QStringLiteral("diagnosticTextFilter"));
    textFilter->setAccessibleDescription(tr("Działa razem z filtrem typu. Wyczyszczenie pola nie usuwa wpisów."));
    textFilter->setAccessibleName(tr("Filtr treści wiadomości diagnostycznych"));
    textFilter->setPlaceholderText(tr("Szukaj w treści logów"));
    auto* findLog = new QShortcut(QKeySequence(QKeySequence::Find), this);
    findLog->setObjectName(QStringLiteral("diagnosticFindText"));
    findLog->setContext(Qt::WidgetWithChildrenShortcut);
    connect(findLog, &QShortcut::activated, textFilter, [textFilter] {
        textFilter->setFocus(Qt::ShortcutFocusReason);
    });
    textFilter->setClearButtonEnabled(true);
    textFilter->setMaxLength(256);
    m_filterLayout->addWidget(textFilter, 1);
    connect(textFilter, &QLineEdit::textChanged, this, [this](const QString& text) {
        const QString query = text.trimmed();
        std::lock_guard<std::mutex> lock(m_messageMutex);
        if (m_messageFilter == query) return;
        m_messageFilter = query;
        rebuildFilteredView();
    });
    m_filterLayout->addWidget(m_chkAutoScroll);
    m_filterLayout->addStretch();
    m_filterBox->setLayout(m_filterLayout);
    
    m_mainLayout->addWidget(m_filterBox);
    
    // ============================================
    // Terminal debugowania (główna część)
    // ============================================
    m_debugTerminal = new QTextEdit(this);
    m_debugTerminal->setObjectName(QStringLiteral("diagnosticLog"));
    m_debugTerminal->setAccessibleName(tr("Dziennik diagnostyczny"));
    m_debugTerminal->setUndoRedoEnabled(false);
    m_debugTerminal->setReadOnly(true);
    m_debugTerminal->setFont(QFont("Courier New", 7));
    m_debugTerminal->setStyleSheet(
        "QTextEdit { "
        "    background-color: #1e1e1e; "
        "    color: #d4d4d4; "
        "    border: 2px solid #3e3e3e; "
        "    border-radius: 5px; "
        "} "
        "QTextEdit:focus { "
        "    border: 2px solid #93c5fd; "
        "}"
    );
    m_debugTerminal->setPlaceholderText(tr("Brak wpisów diagnostycznych."));
    
    m_mainLayout->addWidget(m_debugTerminal, 1); // Stretch factor 1
    
    // ============================================
    // Status Arduino (dół)
    // ============================================
    m_arduinoStatusBox = new QGroupBox(tr("Stan czujnika"), this);
    m_arduinoStatusLayout = new QVBoxLayout();
    
    m_lblPortName = new QLabel(tr("Port: ---"), this);
    m_lblPortName->setObjectName(QStringLiteral("diagnosticPortName"));
    m_lblPortName->setWordWrap(true);
    m_lblPortName->setTextFormat(Qt::PlainText);
    m_lblBaudRate = new QLabel(tr("Szybkość portu: ---"), this);
    m_lblBaudRate->setObjectName(QStringLiteral("diagnosticBaudRate"));
    m_lblBaudRate->setWordWrap(true);
    m_lblBaudRate->setTextFormat(Qt::PlainText);
    const auto baudHint = tr("Prędkość transmisji portu szeregowego w bodach, nie częstotliwość próbkowania.");
    m_lblBaudRate->setToolTip(baudHint);
    m_lblBaudRate->setAccessibleDescription(baudHint);
    m_lblLastDataTime = new QLabel(tr("Ostatnie dane: ---"), this);
    m_lblLastDataTime->setWordWrap(true);
    m_lblLastDataTime->setTextFormat(Qt::PlainText);
    m_lblLastDataTime->setObjectName(QStringLiteral("diagnosticLastDataTime"));
    m_lblLastDataTime->setToolTip(tr("Czas odebrania ostatniej poprawnej próbki pokazanej w tym widoku. "
                                    "To nie jest zegar ani potwierdzenie bieżącej łączności."));
    m_lblLastDataTime->setAccessibleDescription(m_lblLastDataTime->toolTip());
    m_lblRawValue = new QLabel(tr("Wartość surowa: ---"), this);
    m_lblRawValue->setObjectName(QStringLiteral("diagnosticRawValue"));
    m_lblRawValue->setWordWrap(true);
    m_lblRawValue->setTextFormat(Qt::PlainText);
    m_lblCalibratedValue = new QLabel(tr("Wartość skalibrowana: ---"), this);
    m_lblCalibratedValue->setObjectName(QStringLiteral("diagnosticCalibratedValue"));
    m_lblCalibratedValue->setWordWrap(true);
    m_lblCalibratedValue->setTextFormat(Qt::PlainText);
    const auto rawValueDescription = tr("Surowy odczyt czujnika. Nie jest wartością siły w niutonach.");
    m_lblRawValue->setToolTip(rawValueDescription);
    m_lblRawValue->setAccessibleDescription(rawValueDescription);
    const auto calibratedValueDescription = tr("Siła w niutonach, gdy próbka zawiera wartość po kalibracji. "
                                               "Brak wartości nie oznacza zera.");
    m_lblCalibratedValue->setToolTip(calibratedValueDescription);
    m_lblCalibratedValue->setAccessibleDescription(calibratedValueDescription);

    // Live sensor values are snapshots, not diagnostic log events. Refresh
    // their labels at 10 Hz without posting one Qt event per sample.
    m_sensorUiTimer = new QTimer(this);
    m_sensorUiTimer->setObjectName(QStringLiteral("diagnosticSensorUiTimer"));
    m_sensorUiTimer->setInterval(100);
    connect(m_sensorUiTimer, &QTimer::timeout, this, [this]() {
        sensor::SensorData latest;
        QDateTime received;
        {
            std::lock_guard<std::mutex> lock(m_sensorSnapshotMutex);
            if (!m_pendingSensorArrival.isValid()) return;
            latest = m_pendingSensorData;
            received = m_pendingSensorArrival;
            m_pendingSensorArrival = QDateTime{};
        }
        if (!latest.isValid) return;
        m_lastSensorData = latest;
        m_lastDataTime = received;
        m_lblLastDataTime->setText(
            tr("Ostatnie dane: %1").arg(m_lastDataTime.toString("HH:mm:ss.zzz")));
        m_lblRawValue->setText(
            tr("Wartość surowa: %1").arg(m_lastSensorData.value));
        m_lblCalibratedValue->setText(m_lastSensorData.hasCalibratedValue
            ? tr("Wartość skalibrowana: %1 N").arg(
                  QString::number(m_lastSensorData.calibratedValue, 'f', 2))
            : tr("Wartość skalibrowana: brak"));
    });
    // The timer is owned by the visible diagnostic page, not the serial worker.
    
    m_arduinoStatusLayout->addWidget(m_lblPortName);
    m_arduinoStatusLayout->addWidget(m_lblBaudRate);
    m_arduinoStatusLayout->addWidget(m_lblLastDataTime);
    m_arduinoStatusLayout->addWidget(m_lblRawValue);
    m_arduinoStatusLayout->addWidget(m_lblCalibratedValue);
    m_arduinoStatusBox->setLayout(m_arduinoStatusLayout);
    
    m_mainLayout->addWidget(m_arduinoStatusBox);
    
    setLayout(m_mainLayout);
}

void DebugTab::setupDebugTerminal()
{
    addDebugMessage(tr("Uruchomiono terminal diagnostyczny."), "INFO");
    addDebugMessage(tr("Terminal otwarto o %1.").arg(QDateTime::currentDateTime().toString()), "INFO");
    addDebugMessage(tr("Oczekiwanie na dane z czujnika."), "SERIAL");
}

bool DebugTab::matchesFilter(const LogEntry& entry) const
{
    return matchesTextFilter(entry) &&
        matchesTypeFilter(entry, m_filterCombo->currentData().toString());
}

bool DebugTab::matchesTextFilter(const LogEntry& entry) const
{
    return m_messageFilter.isEmpty() ||
        entry.message.contains(m_messageFilter, Qt::CaseInsensitive);
}

bool DebugTab::matchesTypeFilter(const LogEntry& entry, const QString& filter) const
{
    if (filter == QStringLiteral("ALL")) return true;
    if (filter == QStringLiteral("OTHER")) {
        const int index = m_filterCombo->findData(entry.type);
        return index <= 0 || entry.type == QStringLiteral("OTHER");
    }
    return filter == entry.type;
}

void DebugTab::appendVisibleEntry(const LogEntry& entry)
{
    QTextCursor cursor(m_debugTerminal->document());
    cursor.movePosition(QTextCursor::End);
    appendVisibleEntry(cursor, entry);
}

void DebugTab::appendVisibleEntry(QTextCursor& cursor, const LogEntry& entry)
{
    if (m_visibleCount != 0) cursor.insertBlock();
    QTextCharFormat format;
    format.setForeground(getMessageColor(entry.type));
    cursor.insertText(QStringLiteral("[%1] [%2] %3").arg(entry.timestamp, entry.type, entry.message), format);
    ++m_visibleCount;
}

void DebugTab::removeFirstVisibleEntry()
{
    if (m_visibleCount <= 1) {
        m_debugTerminal->clear();
        m_visibleCount = 0;
        return;
    }
    QTextCursor cursor(m_debugTerminal->document());
    cursor.movePosition(QTextCursor::Start);
    cursor.movePosition(QTextCursor::NextBlock, QTextCursor::KeepAnchor);
    cursor.removeSelectedText();
    --m_visibleCount;
}

void DebugTab::updateLogControls()
{
    m_lblMessageCount->setText(tr("Widoczne: %1 / %2").arg(m_visibleCount).arg(m_logEntries.size()));
    m_btnClear->setEnabled(!m_logEntries.isEmpty());
    m_btnExport->setEnabled(m_visibleCount > 0);
    if (m_visibleCount == 0) {
        const QString hint = m_logEntries.isEmpty()
            ? tr("Brak wpisów diagnostycznych.") : tr("Żaden wpis nie pasuje do filtrów.");
        if (m_debugTerminal->placeholderText() != hint)
            m_debugTerminal->setPlaceholderText(hint);
    }
    if (m_autoScroll)
        m_debugTerminal->verticalScrollBar()->setValue(m_debugTerminal->verticalScrollBar()->maximum());
}

void DebugTab::rebuildFilteredView()
{
    m_debugTerminal->clear();
    m_visibleCount = 0;
    QTextCursor cursor(m_debugTerminal->document());
    cursor.movePosition(QTextCursor::End);
    cursor.beginEditBlock();
    if (!m_logEntries.isEmpty()) {
        // The selected type is fixed throughout this synchronous rebuild.
        const QString filter = m_filterCombo->currentData().toString();
        for (const auto& entry : std::as_const(m_logEntries))
            if (matchesTextFilter(entry) && matchesTypeFilter(entry, filter))
                appendVisibleEntry(cursor, entry);
    }
    cursor.endEditBlock();
    updateLogControls();
}

void DebugTab::addDebugMessage(const QString& message, const QString& type)
{
    // All widget and history changes belong to the GUI thread. Queue
    // worker messages in FIFO order with at most one scheduled drain.
    if (QThread::currentThread() != thread()) {
        std::lock_guard<std::mutex> lock(m_pendingMessageMutex);
        m_pendingMessages.push_back({message, type});
        if (!m_messageDrainScheduled) {
            m_messageDrainScheduled = true;
            QMetaObject::invokeMethod(this, [this] { drainPendingMessages(); }, Qt::QueuedConnection);
        }
        return;
    }
    {
        std::lock_guard<std::mutex> lock(m_messageMutex);
        if (!m_debugTerminal) return;
        // Bound both the number and size of retained entries. One plain-text
        // block per message makes eviction independent of the selected filter.
        auto singleLine = [](QString value, int limit) {
            // A supplementary character occupies two UTF-16 code units.
            // If truncation would split it, leave the entire character out.
            if (limit > 0 && value.size() > limit &&
                value.at(limit - 1).isHighSurrogate() && value.at(limit).isLowSurrogate()) {
                --limit;
            }
            value = value.left(limit);
            value.replace(QChar('\r'), QChar(' '));
            value.replace(QChar('\n'), QChar(' '));
            value.replace(QChar(0x2028), QChar(' '));
            value.replace(QChar(0x2029), QChar(' '));
            return value;
        };
        auto boundedLine = [&singleLine](const QString& value, int limit) {
            // QString indexes UTF-16 code units. Do not retain half a character.
            if (value.size() > limit && value.at(limit - 1).isHighSurrogate() &&
                value.at(limit).isLowSurrogate()) {
                --limit;
            }
            return singleLine(value, limit);
        };
        LogEntry entry{QDateTime::currentDateTime().toString("HH:mm:ss.zzz"),
                       boundedLine(type, 64), boundedLine(message, 4096)};
        if (m_logEntries.size() >= m_maxLines) {
            if (matchesFilter(m_logEntries.head())) removeFirstVisibleEntry();
            m_logEntries.dequeue();
        }
        m_logEntries.enqueue(entry);
        if (matchesFilter(entry)) appendVisibleEntry(entry);
        if (m_messageCount < std::numeric_limits<int>::max()) ++m_messageCount;
        updateLogControls();
    }
    emit debugMessageAdded(message, type);
}

void DebugTab::drainPendingMessages()
{
    // Bound the work per event so a diagnostic burst yields to other GUI
    // events. Do not truncate messages or alter the existing retention policy.
    constexpr std::size_t MaximumBatch = 128;
    std::deque<PendingLogMessage> batch;
    quint64 epoch;
    {
        std::lock_guard<std::mutex> lock(m_pendingMessageMutex);
        epoch = m_pendingMessageEpoch;
        while (!m_pendingMessages.empty() && batch.size() < MaximumBatch) {
            batch.push_back(std::move(m_pendingMessages.front()));
            m_pendingMessages.pop_front();
        }
    }
    for (const auto& entry : batch) {
        {
            std::lock_guard<std::mutex> lock(m_pendingMessageMutex);
            if (epoch != m_pendingMessageEpoch) break;
        }
        // A direct notification may clear the log reentrantly. Do not
        // deliver the remainder of an already retired batch after that.
        addDebugMessage(entry.message, entry.type);
    }
    {
        std::lock_guard<std::mutex> lock(m_pendingMessageMutex);
        if (m_pendingMessages.empty()) {
            m_messageDrainScheduled = false;
        } else {
            QMetaObject::invokeMethod(this, [this] { drainPendingMessages(); }, Qt::QueuedConnection);
        }
    }
}

void DebugTab::clearTerminal()
{
    if (QThread::currentThread() != thread()) {
        QMetaObject::invokeMethod(this, [this] { clearTerminal(); }, Qt::QueuedConnection);
        return;
    }
    {
        std::lock_guard<std::mutex> lock(m_pendingMessageMutex);
        ++m_pendingMessageEpoch;
        m_pendingMessages.clear();
        // Keep ownership of any posted drain; fresh messages can reuse it.
    }
    std::lock_guard<std::mutex> lock(m_messageMutex);
    m_logEntries.clear();
    m_messageCount = 0;
    rebuildFilteredView();
}

bool DebugTab::exportLogsToFile(const QString& filename)
{
    if (!m_debugTerminal || m_visibleCount == 0) return false;
    QSaveFile file(filename);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QMessageBox::critical(this, tr("Błąd eksportu"),
                             tr("Nie można zapisać pliku: %1").arg(file.errorString()));
        return false;
    }
    QTextStream out(&file);
    // Keep the export portable, even with a non-UTF-8 desktop locale.
    out.setCodec("UTF-8");
    out << "=== Debug Log Export ===\n";
    out << "Date: " << QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss") << "\n";
    out << "Filter: " << m_filterCombo->currentData().toString() << "\n";
    out << "Visible messages: " << m_visibleCount << "\n";
    out << "Retained messages: " << m_logEntries.size() << "\n\n";
    out << m_debugTerminal->toPlainText();
    out.flush();
    if (out.status() != QTextStream::Ok) {
        QMessageBox::critical(this, tr("Błąd eksportu"),
                             tr("Nie zapisano dziennika: błąd podczas zapisu treści."));
        return false;
    }
    if (!file.commit()) {
        QMessageBox::critical(this, tr("Błąd eksportu"),
                             tr("Nie zapisano dziennika: nie udało się zatwierdzić pliku docelowego."));
        return false;
    }
    return true;
}

void DebugTab::invalidateSerialBinding()
{
    auto binding = std::move(m_serialBinding);
    if (!binding) return;
    std::lock_guard<std::mutex> lock(binding->mutex);
    binding->owner = nullptr;
}

void DebugTab::resetSensorSnapshot()
{
    {
        std::lock_guard<std::mutex> lock(m_sensorSnapshotMutex);
        m_pendingSensorData = sensor::SensorData{};
        m_pendingSensorArrival = QDateTime{};
    }
    m_lastSensorData = sensor::SensorData{};
    m_lastDataTime = QDateTime{};
    m_currentPort.clear();
    m_baudRate = 0;
    m_lblPortName->setText(tr("Port: ---"));
    m_lblBaudRate->setText(tr("Szybkość portu: ---"));
    m_lblLastDataTime->setText(tr("Ostatnie dane: ---"));
    m_lblRawValue->setText(tr("Wartość surowa: ---"));
    m_lblCalibratedValue->setText(tr("Wartość skalibrowana: ---"));
}

void DebugTab::setSerialConnection(std::shared_ptr<sensor::SerialCommunication> serial)
{
    if (m_serialPort == serial) return;
    const bool wasConnected = m_hasArduinoConnection;
    invalidateSerialBinding();
    if (m_serialPort) {
        m_serialPort->removeDataCallback(m_dataCallbackToken);
        m_serialPort->removeConnectionCallback(m_connectionCallbackToken);
        m_dataCallbackToken = 0;
        m_connectionCallbackToken = 0;
    }
    m_serialPort = std::move(serial);
    resetSensorSnapshot();
    m_hasArduinoConnection = false;
    updateConnectionStatus(false);
    if (!m_serialPort) {
        if (wasConnected) emit connectionStatusChanged(false);
        return;
    }

    auto binding = std::make_shared<SerialBinding>();
    binding->owner = this;
    m_serialBinding = binding;
    // Keep the worker independent of GUI latency. The binding gate prevents
    // a copied callback from writing to a replaced or destroyed widget.
    m_dataCallbackToken = m_serialPort->addDataCallback([binding](const sensor::SensorData& data) {
        std::lock_guard<std::mutex> bindingLock(binding->mutex);
        auto* owner = binding->owner;
        if (!owner) return;
        std::lock_guard<std::mutex> lock(owner->m_sensorSnapshotMutex);
        owner->m_pendingSensorData = data;
        owner->m_pendingSensorArrival = data.isValid ? QDateTime::currentDateTime() : QDateTime{};
    });
    m_connectionCallbackToken = m_serialPort->addConnectionCallback([binding](bool connected, const std::string& message) {
        std::lock_guard<std::mutex> bindingLock(binding->mutex);
        auto* owner = binding->owner;
        if (!owner) return;
        const QString qtMessage = QString::fromStdString(message);
        QMetaObject::invokeMethod(owner, [owner, binding, connected, qtMessage]() {
            if (owner->m_serialBinding != binding) return;
            owner->onConnectionStatusChanged(connected, qtMessage);
        }, Qt::QueuedConnection);
    });

    if (m_serialPort->isConnected()) onConnectionStatusChanged(true, tr("Połączenie aktywne"));
    else {
        if (wasConnected) emit connectionStatusChanged(false);
        addDebugMessage("Usługa SerialCommunication gotowa; brak aktywnego połączenia", "SERIAL");
    }
}
bool DebugTab::isArduinoConnected() const
{
    return m_hasArduinoConnection;
}

int DebugTab::getMessageCount() const
{
    return m_messageCount;
}

void DebugTab::setMaxLines(int maxLines)
{
    std::lock_guard<std::mutex> lock(m_messageMutex);
    m_maxLines = qBound(1, maxLines, 10000);
    if (m_logEntries.size() <= m_maxLines) return;

    // A larger limit or eviction of filtered-out entries does not change
    // the visible document. Rebuild only if a displayed entry was removed.
    bool visibleEntryRemoved = false;
    while (m_logEntries.size() > m_maxLines) {
        if (matchesFilter(m_logEntries.head())) visibleEntryRemoved = true;
        m_logEntries.dequeue();
    }
    if (visibleEntryRemoved) rebuildFilteredView();
    else updateLogControls();
}

void DebugTab::registerAsDebugReceiver()
{
    // Rejestrujemy lambda jako callback do DebugManager
    // Dzięki temu wszystkie wiadomości z innych zakładek trafią do DebugTab
    auto debugCallback = [this](const QString& message, const QString& type) {
        addDebugMessage(message, type);
    };
    
    core::DebugManager::instance().registerDebugCallback(debugCallback);
    addDebugMessage("DebugTab registered as central debug receiver", "INFO");
}

void DebugTab::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    m_sensorUiTimer->start();
}

void DebugTab::hideEvent(QHideEvent* event)
{
    m_sensorUiTimer->stop();
    QWidget::hideEvent(event);
}

void DebugTab::onSensorDataReceived(const sensor::SensorData& data)
{
    if (data.isValid) {
        {
            std::lock_guard<std::mutex> lock(m_sensorSnapshotMutex);
            m_pendingSensorData = data;
            m_pendingSensorArrival = QDateTime::currentDateTime();
        }
        // No GUI or timer work on the producer thread. The visible page
        // consumes the newest snapshot on its own 10 Hz timer.
    } else {
        addDebugMessage(tr("Odrzucono nieprawidłowe dane z czujnika."), "WARNING");
    }
}

void DebugTab::onConnectionStatusChanged(bool connected, const QString& message)
{
    m_hasArduinoConnection = connected;
    
    if (connected) {
        m_currentPort = m_serialPort ? QString::fromStdString(m_serialPort->getPortName()) : tr("Nieznany");
        m_baudRate = m_serialPort ? m_serialPort->getBaudRate() : 0;
        
        m_lblPortName->setText(tr("Port: %1").arg(m_currentPort));
        m_lblBaudRate->setText(tr("Szybkość portu: %1 baud").arg(m_baudRate));
        
        addDebugMessage(tr("Połączono z portem szeregowym: %1, %2 baud").arg(m_currentPort).arg(m_baudRate), "SERIAL");
        addDebugMessage(message, "INFO");
    } else {
        resetSensorSnapshot();
        
        addDebugMessage(tr("Rozłączono port szeregowy: %1").arg(message), "WARNING");
    }
    
    updateConnectionStatus(connected);
    emit connectionStatusChanged(connected);
}

void DebugTab::onClearButtonClicked()
{
    clearTerminal();
}

void DebugTab::onExportButtonClicked()
{
    QString filename = QFileDialog::getSaveFileName(
        this,
        tr("Eksportuj widoczne logi diagnostyczne"),
        QString(),
        tr("Pliki tekstowe (*.txt);;Wszystkie pliki (*)")
    );
    
    if (filename.isEmpty()) {
        return;
    }
    // The modal picker can process events that change the visible log.
    if (m_visibleCount == 0) {
        QMessageBox::information(this, tr("Eksport logów"),
                                 tr("Nie zapisano pliku. W widoku nie ma już wpisów diagnostycznych."));
        return;
    }
    exportLogsToFile(filename);
}

void DebugTab::onAutoScrollToggled(bool checked)
{
    m_autoScroll = checked;
    QSettings settings(QSettings::IniFormat, QSettings::UserScope,
                       QStringLiteral("Biofeedback"), QStringLiteral("DebugTab"));
    settings.setFallbacksEnabled(false);
    settings.setValue(QStringLiteral("view/autoScroll"), checked);
    updateLogControls();
}

void DebugTab::onFilterTypeChanged(int /*index*/)
{
    std::lock_guard<std::mutex> lock(m_messageMutex);
    rebuildFilteredView();
}

void DebugTab::updateConnectionStatus(bool connected)
{
    if (!m_lblConnectionStatus) return;
    m_lblConnectionStatus->setText(connected ? tr("Połączono") : tr("Rozłączono"));
    gui::navigation::setConnectionState(*m_lblConnectionStatus, connected);
}

QString DebugTab::formatMessageType(const QString& type) const
{
    return QString("[%1]").arg(type);
}

QColor DebugTab::getMessageColor(const QString& type) const
{
    if (type == "ERROR" || type == "CRITICAL") return QColor(255, 107, 107);
    if (type == "WARNING") return QColor(255, 217, 61);
    if (type == "DATA") return QColor(107, 203, 119);
    if (type == "SERIAL") return QColor(77, 150, 255);
    if (type == "ARDUINO") return QColor(255, 159, 67);
    return QColor(196, 196, 196);
}

} // namespace tab
