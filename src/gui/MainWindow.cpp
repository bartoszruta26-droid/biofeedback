#include "games/GameForce.hpp"
#include "games/ArcadeFeedback.hpp"
#include <memory>
#include <QInputDialog>
#include <QVariant>
#include "gui/MainWindow.hpp"
#include "gui/TabTools.hpp"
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
#include <QTabBar>
#include <QEvent>
#include "gui/NavigationStyle.hpp"
#include "gui/DevicePortControls.hpp"
#include <QCheckBox>
#include <QSignalBlocker>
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
    , m_statusLabel(nullptr)
    , m_dashboardConnectionValue(nullptr)
    , m_dashboardForceValue(nullptr)
    , m_dashboardMeasurementValue(nullptr)
    , m_devicePortCombo(nullptr)
    , m_connectDeviceButton(nullptr)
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
    applyNavigationStyle(false);

    // Shared serial service; UI tabs subscribe independently to its data stream.
    m_serialPort = std::make_shared<sensor::SerialCommunication>();
    m_serialConnectionCallbackToken = m_serialPort->addConnectionCallback(
        [this](bool connected, const std::string& message) {
            const QString deviceName = connected ? QString::fromStdString(m_serialPort->getPortName()) : QString();
            const QString detail = QString::fromStdString(message);
            QMetaObject::invokeMethod(this, [this, connected, deviceName, detail]() {
                updateConnectionStatus(connected, deviceName);
                if (!detail.isEmpty()) addDebugMessage(detail, connected ? "INFO" : "WARNING");
            }, Qt::QueuedConnection);
        });

    setupUI();
    setupMenuBar();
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
    m_tabWidget->tabBar()->setObjectName(QStringLiteral("mainNavigationBar"));
    m_tabWidget->tabBar()->setAccessibleName(tr("Główna nawigacja"));
    
    // Create tabs
    m_patientTab = new tab::PatientTab(this);
    m_measurementTab = new tab::MeasurementTab(this);
    m_outlineTab = new tab::OutlineTab(this);
    m_trainingTab = new tab::TrainingTab(this);
    connect(m_trainingTab, &tab::TrainingTab::practiceRequested, this, [this](const QString& id, bool lesson) {
        if (m_currentGame || m_measurementTab->isMeasurementActive() ||
            m_trainingTab->isTrainingActive() || m_trainingTab->isTrainingPaused() ||
            m_outlineTab->isSessionActive()) {
            QMessageBox::information(this, tr("Trening swobodny"),
                tr("Najpierw zakończ aktywny pomiar, trening lub konspekt."));
            return;
        }
        startGame(id, tab::ExerciseData{}, false, lesson);
    });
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
                    enqueueGameSensorInput(std::abs(sample.value), sample.ingestMonotonicNs, valid);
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
            });
    connect(m_measurementTab, &tab::MeasurementTab::measurementStarted,
            this, [this]() {
                m_isCollectingData = true;
                if (m_dashboardForceValue)
                    m_dashboardForceValue->setText(tr("Brak próbki"));
                if (m_dashboardMeasurementValue)
                    m_dashboardMeasurementValue->setText(tr("Aktywny"));
                emit dataCollectionStarted();
            });
    connect(m_measurementTab, &tab::MeasurementTab::measurementStopped,
            this, [this]() {
                m_isCollectingData = false;
                if (m_dashboardMeasurementValue)
                    m_dashboardMeasurementValue->setText(tr("Bezczynny"));
                emit dataCollectionStopped();
            });
    
    QWidget* dashboard = new QWidget(m_tabWidget);
    dashboard->setObjectName(QStringLiteral("navigationDashboard"));
    QVBoxLayout* dashboardLayout = new QVBoxLayout(dashboard);
    dashboardLayout->setContentsMargins(28, 26, 28, 26);
    QLabel* dashboardTitle = new QLabel(tr("Centrum Biofeedback"), dashboard);
    dashboardTitle->setObjectName(QStringLiteral("dashboardTitle"));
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
        headingLabel->setProperty("dashboardRole", QStringLiteral("heading"));
        QLabel* valueLabel = new QLabel(value, card);
        valueLabel->setObjectName("dashboardValue");
        QLabel* detailLabel = new QLabel(detail, card);
        detailLabel->setProperty("dashboardRole", QStringLiteral("detail"));
        detailLabel->setWordWrap(true);
        cardLayout->addWidget(headingLabel);
        cardLayout->addWidget(valueLabel);
        cardLayout->addWidget(detailLabel);
        if (valueLabelOut) *valueLabelOut = valueLabel;
        return card;
    };
    cards->addWidget(makeDashboardCard(tr("POŁĄCZENIE"), tr("Rozłączono"),
        tr("Urządzenie pomiarowe"), &m_dashboardConnectionValue), 0, 0);
    navigation::setConnectionState(*m_dashboardConnectionValue, false);
    cards->addWidget(makeDashboardCard(tr("OSTATNI ODCZYT"), tr("Brak próbki"),
        tr("Ostatnia próbka modułu pomiarów"), &m_dashboardForceValue), 0, 1);
    cards->addWidget(makeDashboardCard(tr("POMIAR"), tr("Bezczynny"),
        tr("Stan rejestracji sesji"), &m_dashboardMeasurementValue), 1, 0);
    cards->addWidget(makeDashboardCard(tr("TRYB"), tr("Gotowy"),
        tr("Aplikacja desktopowa Qt"), nullptr), 1, 1);
    dashboardLayout->addLayout(cards);
    QLabel* hint = new QLabel(tr("Wybierz kartę na górnym pasku, aby otworzyć moduł."), dashboard);
    hint->setProperty("dashboardRole", QStringLiteral("detail"));
    hint->setWordWrap(true);
    dashboardLayout->addWidget(hint);

    QLabel* deviceHeading = new QLabel(tr("Połączenie z urzą&dzeniem"), dashboard);
    deviceHeading->setProperty("dashboardRole", QStringLiteral("heading"));
    dashboardLayout->addWidget(deviceHeading);
    QHBoxLayout* deviceControls = new QHBoxLayout();
    m_devicePortCombo = new QComboBox(dashboard);
    m_devicePortCombo->setObjectName(QStringLiteral("devicePort"));
    deviceHeading->setBuddy(m_devicePortCombo);
    m_devicePortCombo->setMinimumWidth(260);
    m_devicePortCombo->setMinimumHeight(40);
    m_scanPortsButton = new QPushButton(tr("Odśwież porty"), dashboard);
    m_scanPortsButton->setObjectName(QStringLiteral("deviceScan"));
    m_connectDeviceButton = new QPushButton(tr("Połącz"), dashboard);
    m_connectDeviceButton->setObjectName(QStringLiteral("deviceConnect"));
    m_scanPortsButton->setToolTip(tr("Sprawdź listę portów bez nawiązywania połączenia"));
    m_scanPortsButton->setAccessibleDescription(m_scanPortsButton->toolTip());
    m_scanPortsButton->setProperty("buttonRole", QStringLiteral("secondary"));
    m_scanPortsButton->setIcon(navigation::icon(*this, QStringLiteral("view-refresh"), QStyle::SP_BrowserReload));
    m_connectDeviceButton->setIcon(navigation::icon(*this, QStringLiteral("network-connect"), QStyle::SP_DriveHDIcon));
    deviceControls->addWidget(m_devicePortCombo, 2);
    deviceControls->addWidget(m_scanPortsButton);
    deviceControls->addWidget(m_connectDeviceButton);
    deviceControls->addStretch();
    dashboardLayout->addLayout(deviceControls);
    connect(m_scanPortsButton, &QPushButton::clicked, this, [this]() {
        refreshSerialPorts();
        if (statusBar()) {
            const int count = m_devicePortCombo ? devicecontrols::availablePorts(*m_devicePortCombo).size() : 0;
            const bool hasPorts = count > 0;
            statusBar()->showMessage(hasPorts
                ? tr("Skanowanie zakończone. Wykryto %1 portów szeregowych.").arg(count)
                : tr("Skanowanie zakończone. Nie wykryto portów. Sprawdź USB, zasilanie i uprawnienia systemowe."), 6000);
        }
    });
    connect(m_connectDeviceButton, &QPushButton::clicked, this, &MainWindow::toggleSerialConnection);
    connect(m_devicePortCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, [this](int) { updateDeviceControls(); });
    refreshSerialPorts();

    // Automatic discovery is a program preference, not an acquisition setting.
    m_serialScanTimer = new QTimer(this);
    m_serialScanTimer->setInterval(2000);
    connect(m_serialScanTimer, &QTimer::timeout, this, [this]() {
        if (!m_serialPort || m_serialPort->isConnected() ||
            !m_devicePortCombo || m_devicePortCombo->view()->isVisible())
            return;
        refreshSerialPorts();
    });
    applyDeviceDiscoveryPreference(m_autoScanPorts);

    dashboardLayout->addStretch();
    m_tabWidget->addTab(dashboard, navigation::icon(*this, QStringLiteral("go-home"), QStyle::SP_DirHomeIcon), tr("Pulpit"));
    m_tabWidget->addTab(m_patientTab, navigation::icon(*this, QStringLiteral("system-users"), QStyle::SP_FileDialogListView), tr("Pacjenci"));
    m_tabWidget->addTab(m_measurementTab, navigation::icon(*this, QStringLiteral("utilities-system-monitor"), QStyle::SP_ComputerIcon), tr("Pomiary"));
    m_tabWidget->addTab(m_outlineTab, navigation::icon(*this, QStringLiteral("document-open"), QStyle::SP_DirOpenIcon), tr("Konspekty"));
    m_tabWidget->addTab(m_trainingTab, navigation::icon(*this, QStringLiteral("applications-games"), QStyle::SP_MediaPlay), tr("Gry"));
    m_tabWidget->addTab(m_debugTab, navigation::icon(*this, QStringLiteral("utilities-terminal"), QStyle::SP_MessageBoxInformation), tr("Diagnostyka"));
    // The persistent tab bar owns module navigation and its session policy.
    const auto refreshSessionNavigation = [this]() {
        const bool measuring = m_measurementTab->isMeasurementActive();
        const bool training = m_trainingTab->isTrainingActive() || m_trainingTab->isTrainingPaused();
        const auto setAvailable = [this](QWidget* page, bool available) {
            m_tabWidget->setTabEnabled(m_tabWidget->indexOf(page), available);
        };
        setAvailable(m_patientTab, !measuring && !training);
        setAvailable(m_measurementTab, !training);
        setAvailable(m_trainingTab, !measuring);
    };
    connect(m_trainingTab, &tab::TrainingTab::trainingStarted, this, refreshSessionNavigation);
    connect(m_trainingTab, &tab::TrainingTab::trainingStopped, this, refreshSessionNavigation);
    connect(m_measurementTab, &tab::MeasurementTab::measurementStarted, this, refreshSessionNavigation);
    connect(m_measurementTab, &tab::MeasurementTab::measurementStopped, this, refreshSessionNavigation);
    refreshSessionNavigation();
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
    navigation::setConnectionState(*m_statusLabel, false);
    m_statusLabel->setWordWrap(true);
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
    if (m_debugTab) m_debugTab->clearTerminal();
}

void MainWindow::applyNavigationStyle(bool comfortable)
{
    m_comfortableNavigation = comfortable;
    const bool dark = navigation::useDarkNavigation(m_navigationTheme, QApplication::palette());
    setStyleSheet(navigation::styleSheet(comfortable, dark));
}

void MainWindow::changeEvent(QEvent* event)
{
    QMainWindow::changeEvent(event);
    if (event->type() == QEvent::WindowStateChange && m_actionFullscreen) {
        // Keep F11's toggle in step with changes made outside this action.
        const QSignalBlocker blocker(m_actionFullscreen);
        m_actionFullscreen->setChecked(isFullScreen());
    }
    if (event->type() == QEvent::ApplicationPaletteChange &&
        m_navigationTheme == QStringLiteral("system"))
        applyNavigationStyle(m_comfortableNavigation);
}

void MainWindow::showSettingsDialog()
{
    if (m_settingsWidget && m_settingsWidget->isVisible()) {
        m_settingsWidget->raise();
        m_settingsWidget->activateWindow();
        return;
    }
    if (!m_settingsWidget) {
        m_settingsWidget = new QDialog(this);
        m_settingsWidget->setObjectName(QStringLiteral("applicationSettings"));
        m_settingsWidget->setWindowTitle(tr("Ustawienia programu"));
        m_settingsWidget->setModal(false);
        m_settingsWidget->setMinimumWidth(420);

        auto* layout = new QVBoxLayout(m_settingsWidget);
        layout->setContentsMargins(20, 18, 20, 16);
        layout->setSpacing(12);
        auto* group = new QGroupBox(tr("Wygląd i nawigacja"), m_settingsWidget);
        auto* groupLayout = new QVBoxLayout(group);
        auto* label = new QLabel(tr("&Rozmiar menu i kart:"), group);
        m_navigationDensityCombo = new QComboBox(group);
        m_navigationDensityCombo->setObjectName(QStringLiteral("navigationDensity"));
        m_navigationDensityCombo->setAccessibleDescription(tr("Zmienia tylko rozmiar elementów nawigacji, nie ustawienia pomiaru."));
        m_navigationDensityCombo->addItem(tr("Kompaktowy"), false);
        m_navigationDensityCombo->addItem(tr("Wygodny — większe pola nawigacji"), true);
        label->setBuddy(m_navigationDensityCombo);
        label->setWordWrap(true);
        groupLayout->addWidget(label);
        groupLayout->addWidget(m_navigationDensityCombo);
        auto* themeLabel = new QLabel(tr("&Motyw menu i pulpitu:"), group);
        m_navigationThemeCombo = new QComboBox(group);
        m_navigationThemeCombo->setObjectName(QStringLiteral("navigationTheme"));
        m_navigationThemeCombo->setAccessibleDescription(tr("Zmienia motyw menu, głównych kart i pulpitu, nie kolory wykresów."));
        m_navigationThemeCombo->addItem(tr("Jasny"), QStringLiteral("light"));
        m_navigationThemeCombo->addItem(tr("Ciemny"), QStringLiteral("dark"));
        m_navigationThemeCombo->addItem(tr("Systemowy"), QStringLiteral("system"));
        const int systemThemeIndex = m_navigationThemeCombo->findData(QStringLiteral("system"));
        const auto systemThemeHint = tr("Używa bieżącego motywu systemowego i dostosowuje widok po jego zmianie.");
        m_navigationThemeCombo->setItemData(systemThemeIndex, systemThemeHint, Qt::ToolTipRole);
        m_navigationThemeCombo->setItemData(systemThemeIndex, systemThemeHint, Qt::AccessibleDescriptionRole);
        themeLabel->setBuddy(m_navigationThemeCombo);
        themeLabel->setWordWrap(true);
        groupLayout->addWidget(themeLabel);
        groupLayout->addWidget(m_navigationThemeCombo);
        auto* scopeHint = new QLabel(tr("Motyw obejmuje menu, główne zakładki i pulpit. Wykresy i panele pomiarowe zachowują dotychczasowe kolory."), group);
        scopeHint->setWordWrap(true);
        m_navigationThemeCombo->setAccessibleDescription(scopeHint->text());
        groupLayout->addWidget(scopeHint);
        auto* hint = new QLabel(tr("Jednostkę wyświetlania znajdziesz w Pomiary → Ustawienia karty. "
                                   "Stałą szybkość protokołu pokazuje sekcja Urządzenia i komunikacja. "
                                   "Rozmiar nawigacji nie zmienia częstotliwości próbkowania ani danych pomiarowych."), group);
        hint->setWordWrap(true);
        groupLayout->addWidget(hint);
        layout->addWidget(group);

        auto* devices = new QGroupBox(tr("Urządzenia i komunikacja"), m_settingsWidget);
        auto* deviceLayout = new QVBoxLayout(devices);
        m_autoScanPortsCheck = new QCheckBox(tr("Automaty&cznie odświeżaj porty USB"), devices);
        m_autoScanPortsCheck->setObjectName(QStringLiteral("deviceAutoScan"));
        const auto deviceDiscoveryDescription = tr("Odświeżanie co 2 sekundy, tylko bez połączenia i poza otwartą listą portów. "
            "Ręczne odświeżanie pozostaje dostępne na pulpicie. Ta opcja nie nawiązuje połączenia automatycznie.");
        m_autoScanPortsCheck->setAccessibleDescription(deviceDiscoveryDescription);
        deviceLayout->addWidget(m_autoScanPortsCheck);
        auto* deviceHint = new QLabel(deviceDiscoveryDescription, devices);
        deviceHint->setWordWrap(true);
        deviceLayout->addWidget(deviceHint);
        auto* baudLabel = new QLabel(tr("Szybkość protokołu urządzenia: %1 baud (stała)").arg(sensor::protocol::DefaultBaudRate), devices);
        baudLabel->setWordWrap(true);
        deviceLayout->addWidget(baudLabel);
        baudLabel->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
        baudLabel->setFocusPolicy(Qt::StrongFocus);
        baudLabel->setAccessibleDescription(tr("To informacja tylko do odczytu. Tekst można zaznaczyć i skopiować."));
        layout->addWidget(devices);

        auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel,
                                             Qt::Horizontal, m_settingsWidget);
        buttons->button(QDialogButtonBox::Ok)->setText(tr("Zastosuj"));
        buttons->button(QDialogButtonBox::Ok)->setAccessibleDescription(
            tr("Zapisuje ustawienia programu i zamyka to okno. Nie zmienia ustawień poszczególnych kart."));
        buttons->button(QDialogButtonBox::Cancel)->setText(tr("Anuluj"));
        buttons->button(QDialogButtonBox::Cancel)->setAccessibleDescription(tr("Zamknij ustawienia. Niezastosowane zmiany nie zostaną zapisane."));
        layout->addWidget(buttons);
        connect(buttons, &QDialogButtonBox::accepted, m_settingsWidget, [this]() {
            const bool comfortable = m_navigationDensityCombo->currentData().toBool();
            m_navigationTheme = navigation::normalizedTheme(m_navigationThemeCombo->currentData().toString());
            applyNavigationStyle(comfortable);
            QSettings settings("Biofeedback", "MainWindow");
            settings.setValue("navigation/comfortable", comfortable);
            settings.setValue("navigation/theme", m_navigationTheme);
            applyDeviceDiscoveryPreference(m_autoScanPortsCheck->isChecked());
            settings.setValue("devices/autoScanPorts", m_autoScanPorts);
            m_settingsWidget->accept();
        });
        connect(buttons, &QDialogButtonBox::rejected, m_settingsWidget, &QDialog::reject);
    }
    m_navigationDensityCombo->setCurrentIndex(m_navigationDensityCombo->findData(m_comfortableNavigation));
    m_navigationThemeCombo->setCurrentIndex(m_navigationThemeCombo->findData(m_navigationTheme));
    m_autoScanPortsCheck->setChecked(m_autoScanPorts);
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
    QMenuBar* bar = menuBar();
    bar->setAccessibleName(tr("Menu programu Biofeedback"));
    QMenu* appMenu = bar->addMenu(tr("&Aplikacja"));
    m_actionConfig = appMenu->addAction(tr("&Ustawienia programu…"));
    m_actionConfig->setObjectName(QStringLiteral("applicationPreferences"));
    m_actionConfig->setIcon(navigation::icon(*this, QStringLiteral("preferences-system"), QStyle::SP_FileDialogDetailedView));
    m_actionConfig->setShortcut(QKeySequence::Preferences);
    m_actionConfig->setStatusTip(tr("Otwiera ustawienia programu. Zmiany zatwierdza przycisk Zastosuj."));
    appMenu->addSeparator();
    m_actionExit = appMenu->addAction(tr("&Zakończ"));
    m_actionExit->setObjectName(QStringLiteral("applicationQuit"));
    m_actionExit->setIcon(navigation::icon(*this, QStringLiteral("application-exit"), QStyle::SP_DialogCloseButton));
    m_actionExit->setShortcut(QKeySequence::Quit);
    m_actionExit->setStatusTip(tr("Zamknij program. Jeśli trwa sesja, program poprosi o potwierdzenie."));

    QMenu* viewMenu = bar->addMenu(tr("&Widok"));
    m_actionFullscreen = viewMenu->addAction(tr("&Pełny ekran"));
    m_actionFullscreen->setObjectName(QStringLiteral("applicationFullscreen"));
    m_actionFullscreen->setIcon(navigation::icon(*this, QStringLiteral("view-fullscreen"), QStyle::SP_TitleBarMaxButton));
    m_actionFullscreen->setCheckable(true);
    m_actionFullscreen->setChecked(isFullScreen());
    m_actionFullscreen->setShortcut(QKeySequence(Qt::Key_F11));
    m_actionFullscreen->setStatusTip(tr("Pełny ekran zmienia widok okna bez przełączania karty."));
    connect(m_actionFullscreen, &QAction::toggled, this, [this](bool enabled) {
        if (enabled) showFullScreen();
        else showNormal();
    });

    QMenu* tools = bar->addMenu(tr("&Narzędzia"));
    tools->setObjectName(QStringLiteral("activeTabTools"));
    tools->setAccessibleName(tr("Narzędzia bieżącej karty"));
    moveToTools(tools, m_tabWidget, m_tabWidget->widget(0), QStringLiteral("deviceScan"));
    moveToTools(tools, m_tabWidget, m_patientTab, QStringLiteral("patientFileMenu"));
    moveToTools(tools, m_tabWidget, m_patientTab, QStringLiteral("patientIcfMenu"));
    tools->addSeparator();
    moveToTools(tools, m_tabWidget, m_patientTab, QStringLiteral("patientDelete"), tr("Usuń wybranego pacjenta…"));

    moveToTools(tools, m_tabWidget, m_measurementTab, QStringLiteral("measurementLoadMenu"));
    moveToTools(tools, m_tabWidget, m_measurementTab, QStringLiteral("measurementTrends"));
    moveToTools(tools, m_tabWidget, m_measurementTab, QStringLiteral("measurementCalibrationDetails"), tr("Szczegóły profilu kalibracji…"));
    tools->addSeparator();
    moveToTools(tools, m_tabWidget, m_measurementTab, QStringLiteral("measurementResetSession"), tr("Resetuj sesję pomiarową…"));

    moveToTools(tools, m_tabWidget, m_outlineTab, QStringLiteral("outlineGraphExport"));
    moveToTools(tools, m_tabWidget, m_outlineTab, QStringLiteral("exportRehabilitationReportPdf"));
    moveToTools(tools, m_tabWidget, m_outlineTab, QStringLiteral("outlineGraphResetView"), tr("Przywróć domyślny widok wykresu"));
    tools->addSeparator();
    moveToTools(tools, m_tabWidget, m_outlineTab, QStringLiteral("outlineGraphClear"));

    moveToTools(tools, m_tabWidget, m_trainingTab, QStringLiteral("trainingGameHelp"));
    moveToTools(tools, m_tabWidget, m_trainingTab, QStringLiteral("trainingGameOptions"), tr("Obraz i dźwięk…"));
    tools->addSeparator();
    moveToTools(tools, m_tabWidget, m_trainingTab, QStringLiteral("trainingPlanFiles"));
    moveToTools(tools, m_tabWidget, m_trainingTab, QStringLiteral("trainingExportResults"));

    moveToTools(tools, m_tabWidget, m_debugTab, QStringLiteral("diagnosticExport"));
    tools->addSeparator();
    moveToTools(tools, m_tabWidget, m_debugTab, QStringLiteral("diagnosticClear"), tr("Wyczyść wszystkie logi"));

    QMenu* helpMenu = bar->addMenu(tr("&Pomoc"));
    m_actionAbout = helpMenu->addAction(tr("&O aplikacji"));
    m_actionAbout->setObjectName(QStringLiteral("applicationAbout"));
    m_actionAbout->setIcon(navigation::icon(*this, QStringLiteral("help-about"), QStyle::SP_MessageBoxInformation));
    m_actionAbout->setShortcut(QKeySequence::HelpContents);
    m_actionAbout->setStatusTip(tr("Pokaż wersję i informacje o programie"));
}

void MainWindow::setupStatusBar()
{
    QStatusBar* statusBar = this->statusBar();
    statusBar->showMessage(tr("Gotowy"));
}

void MainWindow::createConnections()
{
    // The global actions below are window commands. Session commands are
    // provided by the corresponding tab and never by parallel UI state.
    connect(m_actionExit, &QAction::triggered, this, &MainWindow::close);
    connect(m_actionConfig, &QAction::triggered, this, &MainWindow::showSettingsDialog);
    connect(m_actionAbout, &QAction::triggered, this, &MainWindow::showAbout);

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
    m_navigationTheme = navigation::normalizedTheme(settings.value("navigation/theme", QStringLiteral("light")).toString());
    applyNavigationStyle(settings.value("navigation/comfortable", false).toBool());
    applyDeviceDiscoveryPreference(settings.value("devices/autoScanPorts", true).toBool());
}

void MainWindow::saveSettings()
{
    QSettings settings("Biofeedback", "MainWindow");
    settings.setValue("window/size", size());
    settings.setValue("window/position", pos());
    // The preference is persisted only by the explicit Apply action.
}

void MainWindow::applyDeviceDiscoveryPreference(bool enabled)
{
    m_autoScanPorts = enabled;
    if (!m_serialScanTimer) return;
    devicecontrols::syncDiscoveryTimer(*m_serialScanTimer, enabled,
        bool(m_serialPort), m_serialPort && m_serialPort->isConnected());
}

void MainWindow::updateDeviceControls()
{
    if (!m_devicePortCombo || !m_scanPortsButton || !m_connectDeviceButton) return;
    // The serial service, not a queued presentation callback, owns the state.
    const bool connected = m_serialPort && m_serialPort->isConnected();
    devicecontrols::apply(*m_devicePortCombo, *m_scanPortsButton,
                          *m_connectDeviceButton, bool(m_serialPort), connected);
    // Connection transitions re-evaluate the saved discovery preference.
    if (m_serialScanTimer)
        devicecontrols::syncDiscoveryTimer(*m_serialScanTimer, m_autoScanPorts,
                                          bool(m_serialPort), connected);
    m_connectDeviceButton->setText(connected ? tr("Rozłącz") : tr("Połącz"));
    m_connectDeviceButton->setToolTip(connected ? tr("Rozłącz urządzenie pomiarowe") :
        (m_connectDeviceButton->isEnabled() ? tr("Połącz z wybranym portem") : tr("Wybierz dostępny port")));
    m_connectDeviceButton->setAccessibleDescription(m_connectDeviceButton->toolTip());
}

void MainWindow::refreshSerialPorts()
{
    if (!m_devicePortCombo) return;
    // Do not change the presented port while a connection is active.
    if (m_serialPort && m_serialPort->isConnected()) {
        updateDeviceControls();
        return;
    }
    const auto discoveredPorts = sensor::SerialCommunication::scanAvailablePorts();
    QStringList ports;
    for (const auto& port : discoveredPorts)
        ports.push_back(QString::fromStdString(port));
    devicecontrols::refresh(*m_devicePortCombo, ports, tr("Wybierz port"), tr("Brak wykrytych portów"));
    m_devicePortCombo->setToolTip(ports.isEmpty()
        ? tr("Nie znaleziono portów. Sprawdź USB, zasilanie i uprawnienia systemowe.")
        : tr("Wybierz port odpowiadający urządzeniu pomiarowemu."));
    m_devicePortCombo->setAccessibleDescription(m_devicePortCombo->toolTip());
    updateDeviceControls();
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
        refreshSerialPorts();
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
    addDebugMessage(tr("Uruchomiono odczyt z portu %1 przy %2 baud").arg(port).arg(sensor::protocol::DefaultBaudRate), "SERIAL");
}

void MainWindow::updateWeightDisplay(double value, bool isRaw)
{
    if (!m_dashboardForceValue) return;
    if (!std::isfinite(value)) {
        m_dashboardForceValue->setText(tr("Brak próbki"));
        return;
    }
    const QString valueText = isRaw
        ? QString("%1 ADC").arg(value, 0, 'f', 0)
        : QString("%1 N").arg(value, 0, 'f', 2);
    m_dashboardForceValue->setText(valueText);
}

void MainWindow::updateConnectionStatus(bool connected, const QString& deviceName)
{
    m_isConnected = connected;
    if (!connected) {
        if (m_dashboardForceValue)
            m_dashboardForceValue->setText(tr("Brak próbki"));
        pauseGameForSignalLoss();
    }
    m_currentDevice = connected ? deviceName : QString();
    updateDeviceControls();
    
    const QString device = deviceName.isEmpty() ? tr("Urządzenie") : deviceName;
    if (m_statusLabel) {
        m_statusLabel->setText(connected ? tr("Status: Połączono z %1").arg(device)
                                         : tr("Status: Rozłączono"));
        navigation::setConnectionState(*m_statusLabel, connected);
    }
    if (m_dashboardConnectionValue) {
        m_dashboardConnectionValue->setText(connected ? tr("Połączono") : tr("Rozłączono"));
        navigation::setConnectionState(*m_dashboardConnectionValue, connected);
    }
}

void MainWindow::startDataCollection()
{
    if (m_measurementTab && m_measurementTab->isEnabled() &&
        !m_measurementTab->isMeasurementActive())
        m_measurementTab->startMeasurement();
}

void MainWindow::stopDataCollection()
{
    if (m_measurementTab && m_measurementTab->isMeasurementActive())
        m_measurementTab->stopMeasurement();
}

void MainWindow::clearGraph()
{
    // Compatibility entry point: use the same guarded reset as the card.
    if (m_measurementTab && m_measurementTab->isEnabled())
        m_measurementTab->requestResetSession();
}

void MainWindow::exportData()
{
    if (m_measurementTab && m_measurementTab->isEnabled())
        m_measurementTab->onSaveData();
}

void MainWindow::openConfiguration()
{
    showSettingsDialog();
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
    if ((m_measurementTab && m_measurementTab->isMeasurementActive()) ||
        (m_trainingTab && (m_trainingTab->isTrainingActive() || m_trainingTab->isTrainingPaused())) ||
        (m_outlineTab && m_outlineTab->isSessionActive())) {
        QMessageBox::StandardButton reply = QMessageBox::question(
            this,
            tr("Potwierdzenie"),
            tr("Trwa pomiar, trening lub sesja konspektu. Czy na pewno chcesz zamknąć aplikację?"),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No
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

void MainWindow::startGame(const QString& gameId, const tab::ExerciseData& exerciseData, bool forOutline, bool lesson)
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

    bool accepted = false;
    const double reference = QInputDialog::getDouble(this, tr("Sterowanie grą"),
        games::controlHint(games::canonicalGameId(gameId)) + QStringLiteral("\n\n") +
        tr("Siła odpowiadająca 100% zakresu sterowania dla tego ćwiczenia [N]"),
        150.0, 0.1, 500.0, 1, &accepted);
    if (!accepted) {
        delete selectedGame;
        if (forOutline && m_outlineTab && m_outlineTab->isSessionActive()) m_outlineTab->stopSession();
        return;
    }
    m_gameReferenceN = reference;
    if (m_trainingTab) m_trainingTab->applyGameOptions(gameId, selectedGame);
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
    int chapter = 0;
    if (!forOutline) {
        m_gameWindow->setWindowModality(Qt::WindowModal);
        auto* guide = new QLabel(games::controlHint(games::canonicalGameId(gameId)), m_gameWindow);
        guide->setWordWrap(true);
        gameLayout->addWidget(guide);
        const auto* mission = games::missionFor(gameId);
        auto* row = new QHBoxLayout;
        auto cues = std::make_shared<games::ArcadeCues>();
        auto* audio = new QCheckBox(tr("Dźwięk"), m_gameWindow);
        audio->setChecked(QSettings("Biofeedback","Biofeedback").value("games/cues", false).toBool());
        cues->enable(audio->isChecked());
        connect(audio, &QCheckBox::toggled, m_gameWindow, [audio, cues](bool on) {
            cues->enable(on);
            if (on && !cues->available()) {
                audio->setChecked(false);
                audio->setText(QObject::tr("Brak aplay"));
                return;
            }
            QSettings("Biofeedback","Biofeedback").setValue("games/cues", on);
            if (on) cues->play(590);
        });
        if (audio->isChecked() && !cues->available()) {
            audio->setChecked(false);
            audio->setText(tr("Brak aplay"));
        }
        connect(selectedGame, &games::GameEngine::soundCue, m_gameWindow,
                [cues](int hz) { cues->play(hz); });
        if (mission) {
            const auto* story = games::storyFor(gameId);
            const auto stageKey = QStringLiteral("games/%1/storyStage").arg(QLatin1String(mission->id));
            chapter = qBound(0,QSettings("Biofeedback","Biofeedback").value(stageKey,0).toInt(),3);
            auto journey = std::make_shared<games::StoryRun>();
            journey->stage = chapter;
            auto* campaign = new QLabel(m_gameWindow);
            campaign->setWordWrap(true);
            gameLayout->addWidget(campaign);
            const auto key = QStringLiteral("games/%1/campaignBest").arg(QLatin1String(mission->id));
            const int best = qMax(0, QSettings("Biofeedback","Biofeedback").value(key,0).toInt());
            auto showProgress = [campaign, mission, journey, story](int score, int record) {
                const auto next = mission->rank(record) == 3 ? QObject::tr("Złoto zdobyte") :
                    QObject::tr("Cel %1 pkt").arg(mission->goal(record));
                campaign->setText(QObject::tr("%1   ·   Medale %2/3   ·   %3   ·   Wynik %4   ·   Rekord %5")
                    .arg(QString::fromUtf8(mission->title)).arg(mission->rank(record))
                    .arg(next).arg(score).arg(record));
                if (story) {
                    const QString line = QString::fromUtf8(story->scenes[journey->stage]);
                    campaign->setText(campaign->text() + QStringLiteral("\n") +
                        (journey->stage == 3 ? QObject::tr("Finał • %1").arg(line) :
                         QObject::tr("Etap %1/3 • %2 • %3/%4 pkt").arg(journey->stage+1)
                          .arg(line).arg(journey->progress).arg(journey->goal(*mission))));
                }
            };
            showProgress(0,best);
            auto record = std::make_shared<int>(best);
            connect(selectedGame, &games::GameEngine::scoreChanged, m_gameWindow,
                    [record, mission, showProgress, selectedGame, cues, key, journey, story,
                     stageKey, previous=0](int score) mutable {
                const int delta = int(qBound<qint64>(-1000000, qint64(score)-previous, 1000000));
                previous = score;
                if (story && !selectedGame->obstacleActive() && journey->advance(*mission, delta)) {
                    QSettings("Biofeedback","Biofeedback").setValue(stageKey,journey->stage);
                    selectedGame->prepareObstacle(QString::fromLatin1(mission->id),journey->stage);
                    selectedGame->celebrateMedal();
                    cues->play(360 + 90*journey->stage, 210 + 45*story->theme);
                }
                const int oldRank = mission->rank(*record);
                *record = qMax(score,*record);
                if (mission->rank(*record) > oldRank) {
                    selectedGame->celebrateMedal();
                    cues->play(1040);
                    QSettings("Biofeedback","Biofeedback").setValue(key,*record);
                }
                showProgress(score,*record);
            });
            connect(selectedGame, &games::GameEngine::gameEnded, m_gameWindow, [record,key](int) {
                QSettings settings("Biofeedback","Biofeedback");
                if (*record > settings.value(key,0).toInt()) settings.setValue(key,*record);
            });
            if (lesson) {
                auto* skip = new QPushButton(tr("Pomiń naukę"), m_gameWindow);
                row->addWidget(skip);
                connect(skip, &QPushButton::clicked, selectedGame, &games::GameEngine::skipLesson);
                connect(selectedGame, &games::GameEngine::lessonEnded, m_gameWindow, [skip,cues]() {
                    skip->hide();
                    cues->play(880);
                });
            }
        }
        row->addWidget(audio);
        m_practiceForce = new QProgressBar(m_gameWindow);
        m_practiceForce->setRange(0, 100);
        m_practiceForce->setFormat(tr("Siła %p%"));
        m_practiceForce->setAccessibleName(tr("Nacisk w procentach zakresu sterowania"));
        row->addWidget(m_practiceForce, 1);
        auto* closePractice = new QPushButton(tr("Zakończ trening swobodny"), m_gameWindow);
        closePractice->setAutoDefault(false);
        connect(closePractice, &QPushButton::clicked, m_gameWindow, &QDialog::reject);
        row->addWidget(closePractice);
        gameLayout->addLayout(row);
    }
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
    if (!forOutline) m_currentGame->prepareObstacle(gameId,chapter);
    if (lesson && !forOutline) m_currentGame->startLesson(gameId);
    else if (!forOutline) m_currentGame->showPrologue(gameId,chapter);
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
        m_recentInputs.clear();
        m_gameSensorInputAvailable = false;
        m_gameInvalidInputAvailable = false;
    }
    m_gameSignalStatus = nullptr;
    m_practiceForce = nullptr;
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
        // Continuous controls use the latest value. Preserve a bounded history
        // for press/release controls until the GUI can check their age.
        if (!m_gameSensorInputAvailable || arrivalNs == 0 ||
            arrivalNs >= m_pendingGameSensorArrivalNs) {
            if (valid && m_gameSensorInputAvailable && m_pendingGameSensorValid &&
                arrivalNs > m_pendingGameSensorArrivalNs) {
                if (m_recentInputs.size() >= 32) m_recentInputs.pop_front();
                m_recentInputs.push_back({m_pendingGameSensorInput, m_pendingGameSensorArrivalNs});
            }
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
        m_recentInputs.clear();
        m_gameSensorInputAvailable = false;
        m_gameInvalidInputAvailable = false;
        m_gameInputDrainScheduled = false;
    }
}

void MainWindow::drainGameSensorInputs()
{
    std::deque<GamePoint> recent;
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
            recent.swap(m_recentInputs);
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
    if (!hasInvalid && hasValue && latestValid && m_currentGame) {
        const auto id = m_currentGame->property("biofeedbackGameId").toString();
        if (id == "flappy" || id == "mario" || id == "reaction_force" || id == "rhythm_force" ||
            id == "balance_tower" || id == "precision_crane" || id == "space_docking" ||
            id == "car_race" || id == "galaga") {
            const auto now = monotonicNowNs();
            for (const auto& point : recent)
                if (point.time <= now && now - point.time < games::GameSignalWatchdog::MaximumAgeNs)
                    forwardSensorToGame(point.value, point.time, true);
        }
    }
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
    const double percent = games::forcePercent(value, m_gameReferenceN);
    if (m_practiceForce) m_practiceForce->setValue(qRound(percent));
    m_currentGame->handleTimedInput(percent, arrivalNs);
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
        m_recentInputs.clear();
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
    if (m_practiceForce) m_practiceForce->reset();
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

    const bool lost = m_currentGame->sessionState() == games::GameEngine::SessionState::Lost;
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
    QMessageBox::information(this, lost ? tr("Przegrana") : tr("Gra ukończona"),
                            tr("Twój wynik: %1 punktów").arg(score));
}

} // namespace gui
