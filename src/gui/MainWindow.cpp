#include "gui/MainWindow.hpp"
#include "core/Version.hpp"
#include "gui/GraphWidget.hpp"
#include "tab/PatientTab.hpp"
#include "tab/MeasurementTab.hpp"
#include "tab/OutlineTab.hpp"
#include "tab/TrainingTab.hpp"
#include "tab/DebugTab.hpp"
#include "games/GameEngine.hpp"
#include "games/SinGame.hpp"
#include "games/PongGame.hpp"
#include "games/FlappyBirdGame.hpp"
#include "games/MarioGame.hpp"
#include "games/TanGame.hpp"
#include "games/ArkanoidGame.hpp"
#include "games/GalagaGame.hpp"
#include "games/GameFactory.hpp"
#include "measurement/Units.hpp"
#include "sensor/SerialCommunication.hpp"
#include <QApplication>
#include <QAbstractItemView>
#include <QDialogButtonBox>
#include <QSettings>
#include <QDateTime>
#include <QTabWidget>
#include <QStackedWidget>
#include <QMessageBox>
#include <QGridLayout>
#include <QFrame>
#include <QScreen>
#include <QGuiApplication>
#include <QShortcut>
#include <QKeySequence>
#include <QMetaObject>
#include <cmath>
#include <chrono>
#include <memory>
#include <algorithm>
#include <utility>
#include <vector>

namespace gui {
namespace {
std::uint64_t monotonicNowNs()
{
    return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count());
}
} // namespace

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , m_graphWidget(nullptr)
    , m_centralWidget(nullptr)
    , m_tabWidget(nullptr)
    , m_patientTab(nullptr)
    , m_measurementTab(nullptr)
    , m_outlineTab(nullptr)
    , m_trainingTab(nullptr)
    , m_debugTab(nullptr)
    , m_gameStack(nullptr)
    , m_currentGame(nullptr)
    , m_gameWindow(nullptr)
    , m_startButton(nullptr)
    , m_stopButton(nullptr)
    , m_clearButton(nullptr)
    , m_exportButton(nullptr)
    , m_configButton(nullptr)
    , m_weightLabel(nullptr)
    , m_weightValue(nullptr)
    , m_statusLabel(nullptr)
    , m_dashboardConnectionValue(nullptr)
    , m_dashboardForceValue(nullptr)
    , m_dashboardMeasurementValue(nullptr)
    , m_samplingRateSpin(nullptr)
    , m_graphDurationSpin(nullptr)
    , m_unitCombo(nullptr)
    , m_devicePortCombo(nullptr)
    , m_connectDeviceButton(nullptr)
    , m_updateTimer(nullptr)
    , m_settingsWidget(nullptr)
    , m_isCollectingData(false)
    , m_isConnected(false)
    , m_debugTerminal(nullptr)
    , m_debugMaxLines(500)
    , m_serialPort(nullptr)
{
    m_gameSignalTimer.setSingleShot(true);
    m_gameSignalTimer.setTimerType(Qt::PreciseTimer);
    connect(&m_gameSignalTimer, &QTimer::timeout, this, &MainWindow::armGameSignalWatchdog);
    setWindowTitle(tr("Biofeedback - Monitor Wagi"));
    setMinimumSize(1024, 640);
    QApplication::setFont(QFont("Arial", 8));
    setStyleSheet("QMainWindow{background:#f3f6fb;color:#18263a;font-size:8pt;} QWidget{font-size:8pt;} QTabWidget::pane{border:1px solid #dce4ef;background:white;border-radius:8px;} QTabBar::tab{background:#e9eef5;color:#40516a;padding:3px 5px;font-size:8pt;} QTabBar::tab:selected{background:white;color:#087f82;font-weight:700;} QFrame#dashboardCard{background:white;border:1px solid #dce4ef;border-radius:10px;} QLabel#dashboardValue{color:#14243a;font-size:10pt;font-weight:700;} QPushButton{background:#087f82;color:white;border:0;border-radius:6px;padding:3px 5px;font-size:8pt;font-weight:600;} QPushButton:hover{background:#06696c;}");
    
    // Shared serial service; UI tabs subscribe independently to its data stream.
    m_serialPort = std::make_shared<sensor::SerialCommunication>();
    m_serialConnectionCallbackToken = m_serialPort->addConnectionCallback(
        [this](bool connected, const std::string& message) {
            const QString deviceName = connected ? QString::fromStdString(m_serialPort->getPortName()) : QString();
            const QString detail = QString::fromStdString(message);
            QMetaObject::invokeMethod(this, [this, connected, deviceName, detail]() {
                updateConnectionStatus(connected, deviceName);
                if (m_connectDeviceButton) m_connectDeviceButton->setText(connected ? tr("Rozłącz") : tr("Połącz"));
                if (!detail.isEmpty()) addDebugMessage(detail, connected ? "INFO" : "WARNING");
            }, Qt::QueuedConnection);
        });

    setupUI();
    setupMenuBar();
    setupToolBar();
    setupStatusBar();
    createConnections();
    loadSettings();
}

MainWindow::~MainWindow()
{
    saveSettings();
    if (m_serialPort) {
        if (m_measurementTab && m_gameMeasurementCallbackToken) {
            const auto engine = m_measurementTab->trainingMeasurementEngine();
            if (engine) engine->unsubscribe(m_gameMeasurementCallbackToken);
            m_gameMeasurementCallbackToken = 0;
        }
        m_serialPort->removeConnectionCallback(m_serialConnectionCallbackToken);
        m_serialConnectionCallbackToken = 0;
        m_serialPort->stopAsyncReading();
        m_serialPort->disconnect();
    }
}

void MainWindow::setupUI()
{
    setupCentralWidget();
}

void MainWindow::setupCentralWidget()
{
    m_centralWidget = new QWidget(this);
    QVBoxLayout* mainLayout = new QVBoxLayout(m_centralWidget);
    mainLayout->setSpacing(0);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    
    // GraphWidget is now managed by MeasurementTab - do not create it here
    m_graphWidget = nullptr;  // Will be accessed via measurementTab()->graphWidget()
    
    // Setup tabs
    setupTabs();
    
    // Add tab widget to main layout
    mainLayout->addWidget(m_tabWidget);
    
    // Setup debug terminal
    setupDebugTerminal();
    
    // Setup control panel with buttons and settings
    setupControlPanel();
    
    // Setup game area (hidden by default) - used for global game management
    createGameArea();
    
    setCentralWidget(m_centralWidget);
    
    // Auto-start data collection will be triggered from Application.cpp after login
    // Do not start here to avoid conflicts with login dialog
}

void MainWindow::setupTabs()
{
    m_tabWidget = new QTabWidget(this);
    m_tabWidget->setDocumentMode(true);
    
    // Create tabs
    m_patientTab = new tab::PatientTab(this);
    m_measurementTab = new tab::MeasurementTab(this);
    m_outlineTab = new tab::OutlineTab(this);
    m_trainingTab = new tab::TrainingTab(this);
    m_debugTab = new tab::DebugTab(this);
    
    // Udostępnij połączenie szeregowe wszystkim zakładkom
    if (m_serialPort) {
        m_measurementTab->setSerialConnection(m_serialPort);
        m_outlineTab->setSerialConnection(m_serialPort);
        m_outlineTab->setMeasurementEngine(m_measurementTab->trainingMeasurementEngine());
        m_trainingTab->setSerialConnection(m_serialPort);
        m_trainingTab->setMeasurementEngine(m_measurementTab->trainingMeasurementEngine());
        m_trainingTab->setSensorCalibrationReady(m_measurementTab->hasCalibrationProfile());
        const auto gameMeasurementEngine = m_measurementTab->trainingMeasurementEngine();
        if (gameMeasurementEngine) {
            m_gameMeasurementCallbackToken = gameMeasurementEngine->subscribe(
                [this](const biofeedback::measurement::MeasurementSample& sample) {
                    const bool valid = sample.isValid() && sample.unit == "N" &&
                        std::isfinite(sample.value);
                    // Full-scale game input corresponds to approximately 15 kgf.
                    // 15 kg × standard gravity (9.80665 m/s²) ≈ 147.1 N;
                    // use a rounded 150 N control range for all games.
                    constexpr double gameReferenceForceN = 150.0;
                    const double normalized = valid ? qBound(
                        0.0, std::abs(sample.value) / gameReferenceForceN * 100.0, 100.0) : 0.0;
                    enqueueGameSensorInput(normalized, sample.ingestMonotonicNs, valid);
                });
        }
        m_debugTab->setSerialConnection(m_serialPort);
    }

    connect(m_measurementTab, &tab::MeasurementTab::calibrationReadinessChanged,
            m_trainingTab, &tab::TrainingTab::setSensorCalibrationReady);
    connect(m_measurementTab, &tab::MeasurementTab::calibrationReadinessChanged,
            this, [this](bool ready) { if (!ready) pauseGameForSignalLoss(); });
    connect(m_patientTab, &tab::PatientTab::currentPatientChanged,
            m_trainingTab, &tab::TrainingTab::setCurrentPatientContext);
    connect(m_patientTab, &tab::PatientTab::currentPatientChanged,
            m_measurementTab, &tab::MeasurementTab::onPatientChanged);
    connect(m_measurementTab, &tab::MeasurementTab::newForceSample,
            this, [this](double value, double, bool isRaw) {
                updateWeightDisplay(value, isRaw);
                if (m_dashboardMeasurementValue)
                    m_dashboardMeasurementValue->setText(isRaw ? tr("Diagnostyka RAW") : tr("Próbka skalibrowana"));
            });
    connect(m_trainingTab, &tab::TrainingTab::trainingStarted,
            m_patientTab, [this]() {
                m_patientTab->setEnabled(false);
                m_measurementTab->setEnabled(false);
            });
    connect(m_trainingTab, &tab::TrainingTab::trainingStopped,
            m_patientTab, [this]() {
                if (!m_measurementTab->isMeasurementActive()) {
                    m_patientTab->setEnabled(true);
                    m_measurementTab->setEnabled(true);
                }
            });
    connect(m_measurementTab, &tab::MeasurementTab::measurementStarted,
            m_patientTab, [this]() {
                m_patientTab->setEnabled(false);
                m_trainingTab->setEnabled(false);
            });
    connect(m_measurementTab, &tab::MeasurementTab::measurementStopped,
            m_patientTab, [this]() {
                if (!m_trainingTab->isTrainingActive() && !m_trainingTab->isTrainingPaused()) {
                    m_patientTab->setEnabled(true);
                    m_trainingTab->setEnabled(true);
                }
            });
    
    QWidget* dashboard = new QWidget(m_tabWidget);
    QVBoxLayout* dashboardLayout = new QVBoxLayout(dashboard);
    dashboardLayout->setContentsMargins(28, 26, 28, 26);
    QLabel* dashboardTitle = new QLabel(tr("Centrum Biofeedback"), dashboard);
    dashboardTitle->setStyleSheet("font-size:12px;font-weight:700;color:#14243a;");
    dashboardLayout->addWidget(dashboardTitle);
    QGridLayout* cards = new QGridLayout();
    cards->setHorizontalSpacing(14);
    cards->setVerticalSpacing(14);
    auto makeDashboardCard = [dashboard](const QString& heading, const QString& value,
                                         const QString& detail, QLabel** valueLabelOut) {
        QFrame* card = new QFrame(dashboard);
        card->setObjectName("dashboardCard");
        QVBoxLayout* cardLayout = new QVBoxLayout(card);
        cardLayout->setContentsMargins(18, 16, 18, 16);
        QLabel* headingLabel = new QLabel(heading, card);
        headingLabel->setStyleSheet("color:#64748b;font-size:8pt;font-weight:600;");
        QLabel* valueLabel = new QLabel(value, card);
        valueLabel->setObjectName("dashboardValue");
        QLabel* detailLabel = new QLabel(detail, card);
        detailLabel->setStyleSheet("color:#74839a;font-size:7pt;");
        cardLayout->addWidget(headingLabel);
        cardLayout->addWidget(valueLabel);
        cardLayout->addWidget(detailLabel);
        if (valueLabelOut) *valueLabelOut = valueLabel;
        return card;
    };
    cards->addWidget(makeDashboardCard(tr("POŁĄCZENIE"), tr("Rozłączono"),
        tr("Urządzenie pomiarowe"), &m_dashboardConnectionValue), 0, 0);
    cards->addWidget(makeDashboardCard(tr("OSTATNI ODCZYT"), tr("-- N"),
        tr("Oczekiwanie na próbkę"), &m_dashboardForceValue), 0, 1);
    cards->addWidget(makeDashboardCard(tr("POMIAR"), tr("Bezczynny"),
        tr("Brak aktywnej sesji"), &m_dashboardMeasurementValue), 1, 0);
    cards->addWidget(makeDashboardCard(tr("TRYB"), tr("Gotowy"),
        tr("Aplikacja desktopowa Qt"), nullptr), 1, 1);
    dashboardLayout->addLayout(cards);
    QLabel* hint = new QLabel(tr("Wybierz moduł, aby przejść do pacjentów, pomiarów lub treningu."), dashboard);
    hint->setStyleSheet("color:#74839a;font-size:8pt;");
    dashboardLayout->addWidget(hint);
    QHBoxLayout* actions = new QHBoxLayout();
    QPushButton* patientsButton = new QPushButton(tr("Pacjenci"), dashboard);
    QPushButton* measurementsButton = new QPushButton(tr("Otwórz pomiary"), dashboard);
    QPushButton* trainingButton = new QPushButton(tr("Gry"), dashboard);
    actions->addWidget(patientsButton); actions->addWidget(measurementsButton); actions->addWidget(trainingButton); actions->addStretch();
    dashboardLayout->addLayout(actions);

    QLabel* deviceHeading = new QLabel(tr("Połączenie z urządzeniem"), dashboard);
    deviceHeading->setStyleSheet("font-size:10px;font-weight:700;color:#24364d;");
    dashboardLayout->addWidget(deviceHeading);
    QHBoxLayout* deviceControls = new QHBoxLayout();
    m_devicePortCombo = new QComboBox(dashboard);
    m_devicePortCombo->setMinimumWidth(260);
    m_devicePortCombo->setMinimumHeight(40);
    QPushButton* scanPortsButton = new QPushButton(tr("Skanuj porty"), dashboard);
    m_connectDeviceButton = new QPushButton(tr("Połącz"), dashboard);
    deviceControls->addWidget(m_devicePortCombo, 2);
    deviceControls->addWidget(scanPortsButton);
    deviceControls->addWidget(m_connectDeviceButton);
    deviceControls->addStretch();
    dashboardLayout->addLayout(deviceControls);
    connect(scanPortsButton, &QPushButton::clicked, this, [this]() {
        refreshSerialPorts();
        if (statusBar()) {
            const int count = m_devicePortCombo ? m_devicePortCombo->count() : 0;
            const bool hasPorts = count > 0 && !m_devicePortCombo->currentData().toString().isEmpty();
            statusBar()->showMessage(hasPorts
                ? tr("Skanowanie zakończone. Wykryto %1 portów szeregowych.").arg(count)
                : tr("Skanowanie zakończone. Nie wykryto portów. Sprawdź USB, zasilanie i uprawnienia systemowe."), 6000);
        }
    });
    connect(m_connectDeviceButton, &QPushButton::clicked, this, &MainWindow::toggleSerialConnection);
    refreshSerialPorts();

    // Detect hot-plugged Arduino boards without requiring an application restart.
    auto* serialScanTimer = new QTimer(this);
    serialScanTimer->setInterval(2000);
    connect(serialScanTimer, &QTimer::timeout, this, [this]() {
        if (!m_serialPort || m_serialPort->isConnected() ||
            !m_devicePortCombo || m_devicePortCombo->view()->isVisible())
            return;
        refreshSerialPorts();
    });
    serialScanTimer->start();

    dashboardLayout->addStretch();
    m_tabWidget->addTab(dashboard, tr("⌂ Pulpit"));
    m_tabWidget->addTab(m_patientTab, tr("📋 Pacjenci"));
    m_tabWidget->addTab(m_measurementTab, tr("📊 Pomiary"));
    m_tabWidget->addTab(m_outlineTab, tr("📚 Konspekty"));
    m_tabWidget->addTab(m_trainingTab, tr("🎮 Gry"));
    m_tabWidget->addTab(m_debugTab, tr("🔍 Debug Terminal"));
    connect(patientsButton, &QPushButton::clicked, this, [this]() { m_tabWidget->setCurrentWidget(m_patientTab); });
    connect(measurementsButton, &QPushButton::clicked, this, [this]() { m_tabWidget->setCurrentWidget(m_measurementTab); });
    connect(trainingButton, &QPushButton::clicked, this, [this]() { m_tabWidget->setCurrentWidget(m_trainingTab); });
    m_tabWidget->setCurrentWidget(dashboard);
}

void MainWindow::setupDebugTerminal()
{
    // Terminal debugowy jest teraz tylko w DebugTab
    // Ta metoda inicjalizuje DebugManager i rejestruje DebugTab jako odbiorcę
    
    // Initial debug message via DebugManager
    addDebugMessage("=== Debug Terminal Initialized ===", "INFO");
    addDebugMessage(QString("Application started at %1").arg(QDateTime::currentDateTime().toString()), "INFO");
    
    // Initialize debug terminals in tabs (they will use DebugManager)
    // Note: setupDebugTerminal methods removed from TrainingTab and MeasurementTab
    // Debug functionality is now centralized in DebugManager
}

void MainWindow::setupControlPanel()
{
    // Create minimal control panel without "Akcje" and "Ustawienia" groups
    // These are now accessible through menu bars (Widok and Narzędzia)
    
    // Status bar at bottom of central widget
    m_statusLabel = new QLabel(tr("Status: Rozłączono"), this);
    m_statusLabel->setStyleSheet("color: orange; font-weight: bold;");
    m_statusLabel->setContentsMargins(10, 5, 10, 5);
    
    // Add status label to main layout
    QVBoxLayout* mainLayout = qobject_cast<QVBoxLayout*>(m_centralWidget->layout());
    if (mainLayout) {
        mainLayout->addWidget(m_statusLabel);
    }
}

void MainWindow::addDebugMessage(const QString& message, const QString& type)
{
    if (!m_debugTerminal) return;
    
    QString timestamp = QDateTime::currentDateTime().toString("hh:mm:ss.zzz");
    QString coloredMessage;
    
    if (type == "ERROR") {
        coloredMessage = QString("<span style='color: #ff6b6b;'>[%1] [ERROR] %2</span><br>").arg(timestamp).arg(message);
    } else if (type == "WARNING") {
        coloredMessage = QString("<span style='color: #ffd93d;'>[%1] [WARNING] %2</span><br>").arg(timestamp).arg(message);
    } else if (type == "DATA") {
        coloredMessage = QString("<span style='color: #6bcb77;'>[%1] [DATA] %2</span><br>").arg(timestamp).arg(message);
    } else if (type == "SERIAL") {
        coloredMessage = QString("<span style='color: #4d96ff;'>[%1] [SERIAL] %2</span><br>").arg(timestamp).arg(message);
    } else {
        coloredMessage = QString("<span style='color: #c4c4c4;'>[%1] [INFO] %2</span><br>").arg(timestamp).arg(message);
    }
    
    m_debugTerminal->append(coloredMessage);
    
    // Limit number of lines to prevent memory issues
    QStringList lines = m_debugTerminal->toPlainText().split("\n");
    if (lines.size() > m_debugMaxLines) {
        QTextCursor cursor(m_debugTerminal->document());
        cursor.movePosition(QTextCursor::Start);
        cursor.select(QTextCursor::BlockUnderCursor);
        cursor.deleteChar(); // Delete the newline after the block
        cursor.deleteChar(); // Delete the block itself
    }
    
    // Auto-scroll to bottom
    m_debugTerminal->verticalScrollBar()->setValue(m_debugTerminal->verticalScrollBar()->maximum());
}

void MainWindow::clearDebugTerminal()
{
    if (m_debugTerminal) {
        m_debugTerminal->clear();
        addDebugMessage("Debug terminal cleared", "INFO");
    }
}

void MainWindow::showSettingsDialog()
{
    if (!m_settingsWidget) {
        m_settingsWidget = new QDialog(this);
        m_settingsWidget->setWindowTitle(tr("Ustawienia"));
        m_settingsWidget->setWindowFlags(Qt::Dialog | Qt::WindowTitleHint |
                                         Qt::WindowSystemMenuHint |
                                         Qt::WindowMinMaxButtonsHint |
                                         Qt::WindowCloseButtonHint);
        m_settingsWidget->setModal(false);
        m_settingsWidget->setMinimumSize(440, 340);
        m_settingsWidget->setWindowModality(Qt::NonModal);

        auto* mainLayout = new QVBoxLayout(m_settingsWidget);
        mainLayout->setContentsMargins(20, 18, 20, 16);
        mainLayout->setSpacing(14);

        auto* settingsGroup = new QGroupBox(tr("Parametry pomiaru"), m_settingsWidget);
        auto* settingsLayout = new QVBoxLayout(settingsGroup);
        settingsLayout->setContentsMargins(16, 18, 16, 16);
        settingsLayout->setSpacing(12);

        auto* samplingLayout = new QHBoxLayout();
        samplingLayout->addWidget(new QLabel(tr("Częstotliwość próbkowania:"), settingsGroup));
        m_samplingRateSpin = new QSpinBox(settingsGroup);
        m_samplingRateSpin->setRange(10, 1000);
        m_samplingRateSpin->setSuffix(tr(" Hz"));
        samplingLayout->addWidget(m_samplingRateSpin);
        settingsLayout->addLayout(samplingLayout);

        auto* durationLayout = new QHBoxLayout();
        durationLayout->addWidget(new QLabel(tr("Czas wykresu:"), settingsGroup));
        m_graphDurationSpin = new QSpinBox(settingsGroup);
        m_graphDurationSpin->setRange(10, 300);
        m_graphDurationSpin->setSuffix(tr(" s"));
        durationLayout->addWidget(m_graphDurationSpin);
        settingsLayout->addLayout(durationLayout);

        auto* unitLayout = new QHBoxLayout();
        unitLayout->addWidget(new QLabel(tr("Jednostka prezentacji:"), settingsGroup));
        m_unitCombo = new QComboBox(settingsGroup);
        m_unitCombo->addItem(tr("Niutony (N)"));
        m_unitCombo->addItem(tr("Kilogramy (kg)"));
        unitLayout->addWidget(m_unitCombo);
        settingsLayout->addLayout(unitLayout);

        auto* weightLayout = new QHBoxLayout();
        m_weightLabel = new QLabel(tr("Ostatni odczyt:"), settingsGroup);
        m_weightValue = new QLabel(tr("0,00 N"), settingsGroup);
        m_weightValue->setStyleSheet("font-size: 12px; font-weight: 700; color: #087f82;");
        m_weightValue->setMinimumWidth(100);
        weightLayout->addWidget(m_weightLabel);
        weightLayout->addWidget(m_weightValue);
        weightLayout->addStretch();
        settingsLayout->addLayout(weightLayout);

        mainLayout->addWidget(settingsGroup);
        mainLayout->addStretch();

        auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel,
                                             Qt::Horizontal, m_settingsWidget);
        buttons->button(QDialogButtonBox::Ok)->setText(tr("OK"));
        buttons->button(QDialogButtonBox::Cancel)->setText(tr("Anuluj"));
        mainLayout->addWidget(buttons);

        connect(buttons, &QDialogButtonBox::accepted, m_settingsWidget, [this]() {
            onSamplingRateChanged(m_samplingRateSpin->value());
            onGraphDurationChanged(m_graphDurationSpin->value());

            QSettings settings("Biofeedback", "MainWindow");
            settings.setValue("sampling/rate", m_samplingRateSpin->value());
            settings.setValue("graph/duration", m_graphDurationSpin->value());
            settings.setValue("measurement/unit", m_unitCombo->currentIndex());
            m_settingsWidget->accept();
        });
        connect(buttons, &QDialogButtonBox::rejected, m_settingsWidget, [this]() {
            QSettings settings("Biofeedback", "MainWindow");
            m_samplingRateSpin->setValue(settings.value("sampling/rate", 100).toInt());
            m_graphDurationSpin->setValue(settings.value("graph/duration", 60).toInt());
            m_unitCombo->setCurrentIndex(settings.value("measurement/unit", 0).toInt());
            m_settingsWidget->reject();
        });
    }

    QSettings settings("Biofeedback", "MainWindow");
    m_samplingRateSpin->setValue(settings.value("sampling/rate", 100).toInt());
    m_graphDurationSpin->setValue(settings.value("graph/duration", 60).toInt());
    m_unitCombo->setCurrentIndex(settings.value("measurement/unit", 0).toInt());

    m_settingsWidget->adjustSize();
    m_settingsWidget->show();
    m_settingsWidget->raise();
    m_settingsWidget->activateWindow();
}

void MainWindow::createGameArea()
{
    // The game host must be managed by the central layout so that it receives
    // valid geometry when a training game is shown.
    m_gameStack = new QStackedWidget(m_centralWidget);
    m_gameStack->setMinimumHeight(320);
    m_gameStack->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    if (auto* layout = qobject_cast<QVBoxLayout*>(m_centralWidget->layout())) {
        layout->addWidget(m_gameStack, 1);
    }
    
    // Placeholder when no game is active
    QWidget* placeholder = new QWidget(m_gameStack);
    QVBoxLayout* placeholderLayout = new QVBoxLayout(placeholder);
    QLabel* placeholderLabel = new QLabel(tr("Gra zostanie uruchomiona po rozpoczęciu sesji treningowej"));
    placeholderLabel->setAlignment(Qt::AlignCenter);
    placeholderLabel->setMinimumHeight(300);
    placeholderLabel->setStyleSheet("font-size: 12px; color: #666;");
    placeholderLayout->addWidget(placeholderLabel);
    
    m_gameStack->addWidget(placeholder);
    
    // Initially hidden - will be shown when game starts
    m_gameStack->hide();
}

void MainWindow::setupMenuBar()
{
    QMenuBar* menuBar = this->menuBar();
    
    // Menu Plik
    QMenu* fileMenu = menuBar->addMenu(tr("&Plik"));
    m_actionExport = fileMenu->addAction(tr("&Eksportuj dane do CSV"));
    m_actionExport->setShortcut(QKeySequence::Save);
    fileMenu->addSeparator();
    m_actionExit = fileMenu->addAction(tr("W&yjście"));
    m_actionExit->setShortcut(QKeySequence::Quit);
    
    // Menu Widok - zawiera Akcje
    QMenu* viewMenu = menuBar->addMenu(tr("&Widok"));
    m_actionStart = viewMenu->addAction(tr("▶ &Rozpocznij"));
    m_actionStop = viewMenu->addAction(tr("⏹ &Zatrzymaj"));
    viewMenu->addSeparator();
    m_actionClear = viewMenu->addAction(tr("&Wyczyść wykres"));
    m_actionClear->setShortcut(QKeySequence::Delete);
    viewMenu->addSeparator();
    QAction* actionClearDebug = viewMenu->addAction(tr("Wyczyść terminal debugowania"));
    connect(actionClearDebug, &QAction::triggered, this, &MainWindow::clearDebugTerminal);
    
    // Disable stop action initially
    m_actionStop->setEnabled(false);
    
    // Menu Narzędzia - zawiera Ustawienia
    QMenu* toolsMenu = menuBar->addMenu(tr("&Narzędzia"));
    m_actionConfig = toolsMenu->addAction(tr("&Ustawienia"));
    m_actionConfig->setShortcut(QKeySequence::Preferences);
    toolsMenu->addSeparator();
    QAction* actionShowSettings = toolsMenu->addAction(tr("Pokaż &panel ustawień"));
    connect(actionShowSettings, &QAction::triggered, this, &MainWindow::showSettingsDialog);
    
    // Menu Pomoc
    QMenu* helpMenu = menuBar->addMenu(tr("&Pomoc"));
    m_actionAbout = helpMenu->addAction(tr("&O aplikacji"));
    m_actionAbout->setShortcut(QKeySequence::HelpContents);
}

void MainWindow::setupToolBar()
{
    // Można dodać pasek narzędzi w przyszłości
}

void MainWindow::setupStatusBar()
{
    QStatusBar* statusBar = this->statusBar();
    statusBar->showMessage(tr("Gotowy"));
}

void MainWindow::createConnections()
{
    // Przyciski (jeśli istnieją - teraz dostępne głównie przez menu)
    if (m_startButton) {
        connect(m_startButton, &QPushButton::clicked, this, &MainWindow::startDataCollection);
    }
    if (m_stopButton) {
        connect(m_stopButton, &QPushButton::clicked, this, &MainWindow::stopDataCollection);
    }
    if (m_clearButton) {
        connect(m_clearButton, &QPushButton::clicked, this, &MainWindow::clearGraph);
    }
    if (m_exportButton) {
        connect(m_exportButton, &QPushButton::clicked, this, &MainWindow::exportData);
    }
    if (m_configButton) {
        connect(m_configButton, &QPushButton::clicked, this, &MainWindow::openConfiguration);
    }
    
    // Akcje menu - Widok (zawiera Akcje)
    connect(m_actionStart, &QAction::triggered, this, &MainWindow::startDataCollection);
    connect(m_actionStop, &QAction::triggered, this, &MainWindow::stopDataCollection);
    connect(m_actionClear, &QAction::triggered, this, &MainWindow::clearGraph);
    
    // Akcje menu - Plik
    connect(m_actionExit, &QAction::triggered, this, &MainWindow::close);
    connect(m_actionExport, &QAction::triggered, this, &MainWindow::exportData);
    
    // Akcje menu - Narzędzia (zawiera Ustawienia)
    connect(m_actionConfig, &QAction::triggered, this, &MainWindow::showSettingsDialog);
    connect(m_actionAbout, &QAction::triggered, this, &MainWindow::showAbout);
    
    // Timer aktualizacji
    m_updateTimer = new QTimer(this);
    m_updateTimer->setInterval(100);  // 100ms
    connect(m_updateTimer, &QTimer::timeout, this, &MainWindow::onUpdateTimerTimeout);
    m_updateTimer->start();
    
    // Connect tabs to game system
    connect(m_outlineTab, &tab::OutlineTab::requestGameStart,
            this, [this](const QString& gameId, const tab::ExerciseData& exerciseData) {
                startGame(gameId, exerciseData, true);
            });
    connect(m_outlineTab, &tab::OutlineTab::requestGameStop, this, [this]() {
        if (m_currentGameFromOutline) stopGame();
    });
    connect(m_outlineTab, &tab::OutlineTab::requestGamePause,
            this, &MainWindow::setOutlineGamePaused);
    
    // GraphWidget is now managed by MeasurementTab - no need for tab change handling here
}

void MainWindow::loadSettings()
{
    QSettings settings("Biofeedback", "MainWindow");
    resize(settings.value("window/size", QSize(1024, 768)).toSize());
    move(settings.value("window/position", QPoint(100, 100)).toPoint());
    
    int samplingRate = settings.value("sampling/rate", 100).toInt();
    int graphDuration = settings.value("graph/duration", 60).toInt();
    
    // Protect against null pointer - widgets may be created in showSettingsDialog
    if (m_samplingRateSpin) {
        m_samplingRateSpin->setValue(samplingRate);
    }
    if (m_graphDurationSpin) {
        m_graphDurationSpin->setValue(graphDuration);
    }
    
    // GraphWidget is now managed by MeasurementTab - settings are handled there
}

void MainWindow::saveSettings()
{
    QSettings settings("Biofeedback", "MainWindow");
    settings.setValue("window/size", size());
    settings.setValue("window/position", pos());
    if (m_samplingRateSpin) {
        settings.setValue("sampling/rate", m_samplingRateSpin->value());
    }
    if (m_graphDurationSpin) {
        settings.setValue("graph/duration", m_graphDurationSpin->value());
    }
}

void MainWindow::refreshSerialPorts()
{
    if (!m_devicePortCombo) return;

    const QString previousPort = m_devicePortCombo->currentData().toString();
    const auto discoveredPorts = sensor::SerialCommunication::scanAvailablePorts();

    QStringList nextItems;
    nextItems.reserve(static_cast<int>(discoveredPorts.size()));
    for (const auto& port : discoveredPorts)
        nextItems.push_back(QString::fromStdString(port));

    QStringList currentItems;
    for (int i = 0; i < m_devicePortCombo->count(); ++i) {
        const QString value = m_devicePortCombo->itemData(i).toString();
        if (!value.isEmpty()) currentItems.push_back(value);
    }

    // Avoid resetting the combo box on every background poll when nothing changed.
    if (currentItems == nextItems &&
        (!nextItems.isEmpty() || (m_devicePortCombo->count() == 1 &&
                                  m_devicePortCombo->currentData().toString().isEmpty())))
        return;

    m_devicePortCombo->clear();
    for (const QString& port : nextItems)
        m_devicePortCombo->addItem(port, port);

    if (nextItems.isEmpty()) {
        m_devicePortCombo->addItem(tr("Brak wykrytych portów"), QString());
        m_devicePortCombo->setToolTip(
            tr("Nie znaleziono urządzeń szeregowych. Podłącz Arduino i sprawdź, czy system utworzył /dev/ttyACM* lub /dev/ttyUSB*."));
        return;
    }

    const int previousIndex = m_devicePortCombo->findData(previousPort);
    if (previousIndex >= 0)
        m_devicePortCombo->setCurrentIndex(previousIndex);
    m_devicePortCombo->setToolTip(
        tr("Wykryte porty szeregowe. Wybierz port odpowiadający płytce Arduino."));
}

void MainWindow::toggleSerialConnection()
{
    if (!m_serialPort) {
        QMessageBox::warning(this, tr("Urządzenie"), tr("Usługa portu szeregowego nie jest dostępna."));
        return;
    }
    if (m_serialPort->isConnected()) {
        m_serialPort->disconnect();
        updateConnectionStatus(false);
        if (m_connectDeviceButton) m_connectDeviceButton->setText(tr("Połącz"));
        addDebugMessage(tr("Rozłączono urządzenie pomiarowe"), "SERIAL");
        return;
    }

    const QString port = m_devicePortCombo ? m_devicePortCombo->currentData().toString() : QString();
    if (port.isEmpty()) {
        QMessageBox::information(this, tr("Urządzenie"), tr("Najpierw wybierz wykryty port szeregowy."));
        refreshSerialPorts();
        return;
    }
    if (!m_serialPort->connect(port.toStdString(), sensor::protocol::DefaultBaudRate)) {
        updateConnectionStatus(false);
        const QString error = QString::fromStdString(m_serialPort->getLastError());
        QString detail = tr("Nie udało się otworzyć portu %1.").arg(port);
        if (!error.isEmpty())
            detail += tr("\n\nSzczegóły systemowe: %1").arg(error);
#ifndef _WIN32
        if (error.contains(QStringLiteral("Permission denied"), Qt::CaseInsensitive)) {
            detail += tr("\n\nBrak uprawnień do portu. W Debianie dodaj użytkownika do grupy dialout poleceniem:\nsudo usermod -aG dialout $USER\nNastępnie wyloguj się i zaloguj ponownie.");
        }
#endif
        QMessageBox::warning(this, tr("Połączenie z urządzeniem"), detail);
        addDebugMessage(tr("Nie udało się połączyć z %1: %2").arg(port, error), "ERROR");
        return;
    }
    m_serialPort->startAsyncReading();
    updateConnectionStatus(true, port);
    if (m_connectDeviceButton) m_connectDeviceButton->setText(tr("Rozłącz"));
    addDebugMessage(tr("Uruchomiono odczyt z portu %1 przy %2 baud").arg(port).arg(sensor::protocol::DefaultBaudRate), "SERIAL");
}

void MainWindow::updateWeightDisplay(double value, bool isRaw)
{
    const QString valueText = isRaw
        ? QString("%1 ADC").arg(value, 0, 'f', 0)
        : QString("%1 N").arg(value, 0, 'f', 2);
    if (m_weightValue) m_weightValue->setText(valueText);
    if (m_dashboardForceValue) m_dashboardForceValue->setText(valueText);
}

void MainWindow::updateConnectionStatus(bool connected, const QString& deviceName)
{
    m_isConnected = connected;
    if (!connected) pauseGameForSignalLoss();
    m_currentDevice = connected ? deviceName : QString();
    if (m_connectDeviceButton) m_connectDeviceButton->setText(connected ? tr("Rozłącz") : tr("Połącz"));
    
    const QString device = deviceName.isEmpty() ? tr("Urządzenie") : deviceName;
    if (connected) {
        if (m_statusLabel) { m_statusLabel->setText(tr("Status: Połączono z %1").arg(device)); m_statusLabel->setStyleSheet("color:#087f82;font-weight:bold;"); }
        if (m_dashboardConnectionValue) m_dashboardConnectionValue->setText(tr("Połączono"));
    } else {
        if (m_statusLabel) { m_statusLabel->setText(tr("Status: Rozłączono")); m_statusLabel->setStyleSheet("color:#b7791f;font-weight:bold;"); }
        if (m_dashboardConnectionValue) m_dashboardConnectionValue->setText(tr("Rozłączono"));
    }
}

void MainWindow::startDataCollection()
{
    if (m_isCollectingData) return;
    
    m_isCollectingData = true;
    if (m_dashboardMeasurementValue) m_dashboardMeasurementValue->setText(tr("Aktywny"));
    if (m_startButton) m_startButton->setEnabled(false);
    if (m_stopButton) m_stopButton->setEnabled(true);
    m_actionStart->setEnabled(false);
    m_actionStop->setEnabled(true);
    
    // Add debug message when data collection starts
    addDebugMessage("Data collection started via menu Widok->Rozpocznij", "INFO");
    
    emit dataCollectionStarted();
}

void MainWindow::stopDataCollection()
{
    if (!m_isCollectingData) return;
    
    m_isCollectingData = false;
    if (m_dashboardMeasurementValue) m_dashboardMeasurementValue->setText(tr("Bezczynny"));
    if (m_startButton) m_startButton->setEnabled(true);
    if (m_stopButton) m_stopButton->setEnabled(false);
    m_actionStart->setEnabled(true);
    m_actionStop->setEnabled(false);
    
    // Add debug message when data collection stops
    addDebugMessage("Data collection stopped via menu Widok->Zatrzymaj", "INFO");
    
    emit dataCollectionStopped();
}

void MainWindow::clearGraph()
{
    // GraphWidget is now managed by MeasurementTab - delegate to it
    if (m_measurementTab) {
        m_measurementTab->resetSession();  // This clears the ForcePlotWidget data
    }
}

void MainWindow::exportData()
{
    // Export functionality is now handled by MeasurementTab
    if (m_measurementTab) {
        m_measurementTab->onSaveMeasurementJSON();  // Or onSaveData() for CSV export
    } else {
        QMessageBox::warning(this, tr("Błąd"), tr("Zakładka pomiarów nie jest zainicjalizowana."));
    }
}

void MainWindow::openConfiguration()
{
    // Dialog konfiguracji można rozszerzyć w przyszłości
    QMessageBox::information(this, tr("Konfiguracja"), 
                            tr("Okno konfiguracji będzie dostępne w przyszłej wersji."));
}

void MainWindow::showAbout()
{
    QMessageBox::about(this, tr("O aplikacji"),
        tr("<h2>Biofeedback - Monitor Wagi</h2>"
           "<p>Wersja " BIOFEEDBACK_BUILD_VERSION "</p>"
           "<p>Aplikacja do monitorowania i wizualizacji danych z czujników siły.</p>"
           "<p>&copy; 2024 Biofeedback Team</p>"));
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    if (m_isCollectingData) {
        QMessageBox::StandardButton reply = QMessageBox::question(
            this,
            tr("Potwierdzenie"),
            tr("Trwa zbieranie danych. Czy na pewno chcesz zamknąć aplikację?"),
            QMessageBox::Yes | QMessageBox::No
        );
        
        if (reply != QMessageBox::Yes) {
            event->ignore();
            return;
        }
    }
    
    saveSettings();
    event->accept();
}

void MainWindow::onSamplingRateChanged(int rate)
{
    emit samplingRateChanged(rate);
}

void MainWindow::onGraphDurationChanged(int seconds)
{
    // GraphWidget is now managed by MeasurementTab - settings are handled there
    emit graphDurationChanged(seconds);
}

void MainWindow::onAutoScaleToggled(bool enabled)
{
    emit autoScaleToggled(enabled);
}

void MainWindow::onUpdateTimerTimeout()
{
    // Okresowa aktualizacja UI
    // Dodajemy debug message co 10 wywołań (co ~1 sekundę)
    static int callCount = 0;
    callCount++;
    if (callCount % 10 == 0 && m_debugTerminal) {
        // Można dodać okresowe logowanie statusu
    }
}

void MainWindow::startGame(const QString& gameId, const tab::ExerciseData& exerciseData, bool forOutline)
{
    qDebug() << "Starting game:" << gameId << "for exercise:" << exerciseData.name;

    stopGame();

    const auto failStart = [this, forOutline](const QString& title, const QString& message) {
        // End the active outline before displaying a modal warning.
        // Do not count the failed exercise as completed.
        if (forOutline && m_outlineTab && m_outlineTab->isSessionActive())
            m_outlineTab->stopSession();
        QMessageBox::warning(this, title, message);
    };

    if (gameId.trimmed().isEmpty() || gameId == "-- Wybierz grę --") {
        failStart(tr("Brak gry"),
                             tr("Nie wybrano gry do uruchomienia."));
        return;
    }

    games::GameEngine* selectedGame = games::createGame(gameId, nullptr);
    if (!selectedGame) {
        failStart(tr("Gra niedostępna"),
                             tr("Ta gra nie ma jeszcze aktywnej implementacji: %1").arg(gameId));
        return;
    }

    if (!m_serialPort || !m_serialPort->isConnected()) {
        delete selectedGame;
        failStart(tr("Brak urządzenia"),
                             tr("Podłącz czujnik HX711 przed uruchomieniem gry."));
        return;
    }

    if (!m_measurementTab || !m_measurementTab->hasCalibrationProfile()) {
        delete selectedGame;
        failStart(tr("Brak kalibracji"),
                             tr("Zapisz i wczytaj profil kalibracji czujnika przed uruchomieniem gry."));
        return;
    }

    // Every game receives calibrated force through the shared SI measurement stream.
    // Games run in their own top-level window, not inside the small dashboard stack.
    // This gives the renderer the full available desktop area and keyboard focus.
    m_gameWindow = new QDialog(this, Qt::Window);
    m_gameWindow->setWindowTitle(tr("Biofeedback — %1").arg(selectedGame->gameName()));
    m_gameWindow->setModal(false);
    m_gameWindow->setMinimumSize(640, 400);
    m_gameWindow->setAttribute(Qt::WA_DeleteOnClose, false);
    auto* leaveFullscreen = new QShortcut(QKeySequence(Qt::Key_Escape), m_gameWindow);
    connect(leaveFullscreen, &QShortcut::activated, m_gameWindow, [this]() {
        if (!m_gameWindow) return;
        m_gameWindow->showNormal();
        m_gameWindow->raise();
        m_gameWindow->activateWindow();
    });
    auto* gameLayout = new QVBoxLayout(m_gameWindow);
    gameLayout->setContentsMargins(0, 0, 0, 0);
    gameLayout->setSpacing(0);
    selectedGame->setParent(m_gameWindow);
    selectedGame->setMinimumSize(600, 360);
    selectedGame->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    m_gameSignalStatus = new QLabel(m_gameWindow);
    m_gameSignalStatus->setWordWrap(true);
    m_gameSignalStatus->setStyleSheet(QStringLiteral("color:#b45309;background:#fff7ed;padding:8px;font-weight:bold;"));
    m_gameSignalStatus->hide();
    gameLayout->addWidget(m_gameSignalStatus);
    gameLayout->addWidget(selectedGame, 1);

    m_currentGame = selectedGame;
    m_currentGameFromOutline = forOutline;
    connect(m_currentGame, &games::GameEngine::gameEnded,
            this, [this, selectedGame](int score) {
                if (m_currentGame == selectedGame) onGameFinished(score);
            });
    connect(m_gameWindow, &QDialog::rejected, this, [this, selectedGame]() {
        if (m_currentGame != selectedGame) return;
        const bool fromOutline = m_currentGameFromOutline;
        stopGame();
        // Closing the window is cancellation, not successful completion.
        if (fromOutline && m_outlineTab && m_outlineTab->isSessionActive())
            m_outlineTab->stopSession();
    });

    const QRect available = QGuiApplication::primaryScreen()
        ? QGuiApplication::primaryScreen()->availableGeometry() : QRect(0, 0, 1280, 800);
    m_gameWindow->setGeometry(available);
    m_gameWindow->showFullScreen();
    m_gameWindow->raise();
    m_gameWindow->activateWindow();
    m_gameSignalWatchdog.begin(monotonicNowNs());
    m_currentGame->start();
    armGameSignalWatchdog();
    m_currentGame->setFocus(Qt::OtherFocusReason);

    qDebug() << "Game started in dedicated window:" << m_currentGame->gameName();
}

void MainWindow::stopGame()
{
    m_gameSignalTimer.stop();
    m_gameSignalWatchdog.clear();
    {
        std::lock_guard<std::mutex> lock(m_gameInputQueueMutex);
        m_gameSensorInputAvailable = false;
        m_gameInvalidInputAvailable = false;
    }
    m_gameSignalStatus = nullptr;
    m_currentGameFromOutline = false;
    m_gameSignalLost = false;
    if (!m_currentGame)
        return;

    // Odłącz callback przed stop(): gameEnded może wywołać onGameFinished(),
    // które również sprząta widget. Ustawienie wskaźnika na nullptr przed
    // emisją sygnałów chroni przed rekurencyjnym i podwójnym usuwaniem.
    games::GameEngine* game = m_currentGame;
    QDialog* gameWindow = m_gameWindow;
    m_currentGame = nullptr;
    m_gameWindow = nullptr;
    disconnect(game, nullptr, this, nullptr);
    game->stop();
    if (gameWindow) {
        gameWindow->close();
        gameWindow->deleteLater(); // Owns and destroys the game widget.
    } else {
        game->deleteLater();
    }
    qDebug() << "Game stopped";
}

void MainWindow::enqueueGameSensorInput(double value, std::uint64_t arrivalNs, bool valid)
{
    bool scheduleDrain = false;
    {
        std::lock_guard<std::mutex> lock(m_gameInputQueueMutex);
        // Game control is state-based: only the newest valid force value is
        // useful. Replaying a backlog makes the game respond to stale input.
        if (!m_gameSensorInputAvailable || arrivalNs == 0 ||
            arrivalNs >= m_pendingGameSensorArrivalNs) {
            m_pendingGameSensorInput = value;
            m_pendingGameSensorArrivalNs = arrivalNs;
            m_pendingGameSensorValid = valid;
            m_gameSensorInputAvailable = true;
        }
        if (!valid && (!m_gameInvalidInputAvailable || arrivalNs == 0 ||
            arrivalNs >= m_pendingGameInvalidArrivalNs)) {
            m_pendingGameInvalidArrivalNs = arrivalNs;
            m_gameInvalidInputAvailable = true;
        }
        if (!m_gameInputDrainScheduled) {
            m_gameInputDrainScheduled = true;
            scheduleDrain = true;
        }
    }
    if (!scheduleDrain) return;

    const bool queued = QMetaObject::invokeMethod(this, [this]() {
        drainGameSensorInputs();
    }, Qt::QueuedConnection);
    if (!queued) {
        std::lock_guard<std::mutex> lock(m_gameInputQueueMutex);
        m_gameSensorInputAvailable = false;
        m_gameInvalidInputAvailable = false;
        m_gameInputDrainScheduled = false;
    }
}

void MainWindow::drainGameSensorInputs()
{
    double latestValue = 0.0;
    bool hasValue = false;
    std::uint64_t latestArrivalNs = 0, invalidArrivalNs = 0;
    bool latestValid = false, hasInvalid = false;
    {
        std::lock_guard<std::mutex> lock(m_gameInputQueueMutex);
        if (m_gameSensorInputAvailable) {
            latestValue = m_pendingGameSensorInput;
            latestArrivalNs = m_pendingGameSensorArrivalNs;
            latestValid = m_pendingGameSensorValid;
            m_gameSensorInputAvailable = false;
            hasValue = true;
        }
        hasInvalid = m_gameInvalidInputAvailable;
        invalidArrivalNs = m_pendingGameInvalidArrivalNs;
        m_gameInvalidInputAvailable = false;
        // Clear the scheduled flag while holding the same mutex used by the
        // producer. A racing producer will then schedule the next GUI drain.
        m_gameInputDrainScheduled = false;
    }

    if (hasInvalid) forwardSensorToGame(0.0, invalidArrivalNs, false);
    if (hasValue && latestValid)
        forwardSensorToGame(latestValue, latestArrivalNs, latestValid);
}

void MainWindow::forwardSensorToGame(double value, std::uint64_t arrivalNs, bool valid)
{
    if (!m_currentGame || !m_currentGame->isRunning() || m_currentGame->isPaused()) return;
    const auto decision = m_gameSignalWatchdog.accept(arrivalNs, monotonicNowNs(), valid);
    if (decision == games::GameSignalWatchdog::Decision::Ignore) return;
    if (decision == games::GameSignalWatchdog::Decision::Pause ||
        !m_serialPort || !m_serialPort->isConnected() ||
        !m_measurementTab || !m_measurementTab->hasCalibrationProfile()) {
        pauseGameForSignalLoss();
        return;
    }
    m_currentGame->handleSensorInput(value);
    armGameSignalWatchdog();
}

void MainWindow::armGameSignalWatchdog()
{
    if (!m_currentGame || !m_currentGame->isRunning() || m_currentGame->isPaused()) {
        m_gameSignalTimer.stop();
        return;
    }
    if (m_gameSignalWatchdog.expired(monotonicNowNs())) {
        pauseGameForSignalLoss();
        return;
    }
    const int remaining = m_gameSignalWatchdog.remainingMs(monotonicNowNs());
    if (remaining <= 0) {
        pauseGameForSignalLoss();
        return;
    }
    m_gameSignalTimer.start(remaining);
}

void MainWindow::setOutlineGamePaused(bool paused)
{
    if (!m_currentGameFromOutline || !m_currentGame || !m_currentGame->isRunning()) return;
    if (!paused && !m_currentGame->isPaused()) return;
    if (!paused && (m_gameSignalLost || !m_serialPort || !m_serialPort->isConnected() ||
        !m_measurementTab || !m_measurementTab->hasCalibrationProfile())) {
        pauseGameForSignalLoss();
        return;
    }

    m_gameSignalTimer.stop();
    m_gameSignalWatchdog.clear();
    {
        std::lock_guard<std::mutex> lock(m_gameInputQueueMutex);
        m_gameSensorInputAvailable = false;
        m_gameInvalidInputAvailable = false;
    }
    if (paused) {
        m_currentGame->pause();
        return;
    }
    // Start a new monotonic input epoch. Samples from before resume cannot
    // refresh the watchdog or control the resumed game.
    m_gameSignalWatchdog.begin(monotonicNowNs());
    m_currentGame->resume();
    armGameSignalWatchdog();
}

void MainWindow::pauseGameForSignalLoss()
{
    m_gameSignalTimer.stop();
    m_gameSignalWatchdog.clear();
    if (!m_currentGame || !m_currentGame->isRunning()) return;
    m_gameSignalLost = true;
    m_currentGame->pause();
    if (m_gameSignalStatus) {
        m_gameSignalStatus->setText(tr("Gra wstrzymana: brak aktualnego sygnału siły. "
            "Zamknij okno i uruchom grę ponownie po przywróceniu sygnału."));
        m_gameSignalStatus->show();
    }
    if (m_currentGameFromOutline && m_outlineTab)
        m_outlineTab->pauseSession();
    addDebugMessage(tr("Gra wstrzymana: utrata sygnału czujnika."), "WARNING");
}

void MainWindow::onGameFinished(int score)
{
    if (!m_currentGame) return;
    qDebug() << "Game finished with score:" << score;
    const bool fromOutline = m_currentGameFromOutline;

    // Dispose of the old game before notifying the outline: that notification
    // can synchronously start a different game. Never stop that replacement.
    stopGame();
    if (fromOutline) {
        if (m_outlineTab && m_outlineTab->isSessionActive())
            m_outlineTab->onGameFinished(score);
        statusBar()->showMessage(tr("Wynik gry: %1 punktów").arg(score), 5000);
        return;
    }

    // Show result for standalone games only
    QMessageBox::information(this, tr("Koniec gry"), 
                            tr("Twój wynik: %1 punktów").arg(score));
}

} // namespace gui
