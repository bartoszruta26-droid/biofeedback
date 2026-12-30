#ifndef GUI_MAINWINDOW_HPP
#define GUI_MAINWINDOW_HPP

#include <QMainWindow>
#include <QProgressBar>
#include <QDialog>
#include <QWidget>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QLabel>
#include <QTimer>
#include <QMenuBar>
#include <QMenu>
#include <QAction>
#include <QStatusBar>
#include <QGroupBox>
#include <QSpinBox>
#include <QDoubleSpinBox>
#include <QComboBox>
#include <QCheckBox>
#include <QMessageBox>
#include <QFileDialog>
#include <QCloseEvent>
#include <QTabWidget>
#include <QStackedWidget>
#include <QTextEdit>
#include <QDateTime>
#include <QScrollBar>

#include <deque>
#include <mutex>
#include <cstdint>
#include "games/GameSignalWatchdog.hpp"

#include "GraphWidget.hpp"
#include "tab/OutlineTab.hpp"
#include "sensor/SerialCommunication.hpp"
#include "measurement/MeasurementEngine.hpp"

namespace gui {

class DebugTab;

}

namespace tab {
    class PatientTab;
    class MeasurementTab;
    class OutlineTab;
    class TrainingTab;
    class DebugTab;
}

namespace games {
    class GameEngine;
}

namespace gui {

/**
 * @class MainWindow
 * @brief Główne okno aplikacji do monitorowania i wizualizacji danych z wagi
 * 
 * MainWindow stanowi główny interfejs użytkownika aplikacji, zapewniając:
 * - Wyświetlanie wykresu rzeczywistego czasu z GraphWidget
 * - Panel sterowania z przyciskami i ustawieniami
 * - Pasek menu z opcjami konfiguracji i pomocy
 * - Pasek statusu z informacjami o połączeniu i aktualnych pomiarach
 */
class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

    /**
     * @brief Pobiera wskaźnik do widgetu wykresu
     * @return Wskaźnik na GraphWidget
     */
    GraphWidget* graphWidget() const { return m_graphWidget; }

    /**
     * @brief Pobiera wskaźnik do terminala debugowania
     * @return Wskaźnik na QTextEdit (debug terminal)
     */
    QTextEdit* debugTerminal() const { return m_debugTerminal; }

    /**
     * @brief Aktualizuje wyświetlaną wartość wagi
     * @param weight Wartość wagi do wyświetlenia
     */
    void updateWeightDisplay(double value, bool isRaw = false);

    /**
     * @brief Aktualizuje status połączenia z urządzeniem
     * @param connected true jeśli połączono, false w przeciwnym razie
     * @param deviceName Nazwa urządzenia (opcjonalna)
     */
    void updateConnectionStatus(bool connected, const QString& deviceName = QString());

    /**
     * @brief Sprawdza czy dane są zbierane
     * @return true jeśli zbieranie jest aktywne
     */
    bool isDataCollecting() const { return m_isCollectingData; }

    /**
     * @brief Pobiera zakładkę pacjentów
     */
    tab::PatientTab* patientTab() const { return m_patientTab; }

    /**
     * @brief Pobiera zakładkę pomiarów
     */
    tab::MeasurementTab* measurementTab() const { return m_measurementTab; }

    /**
     * @brief Pobiera zakładkę konspektów rehabilitacyjnych
     */
    tab::OutlineTab* outlineTab() const { return m_outlineTab; }

    /**
     * @brief Pobiera zakładkę gier
     */
    tab::TrainingTab* trainingTab() const { return m_trainingTab; }

    /**
     * @brief Pobiera zakładkę DebugTab
     */
    tab::DebugTab* debugTab() const { return m_debugTab; }

    /**
     * @brief Uruchamia grę w zakładce gier
     * @param gameId ID gry do uruchomienia
     * @param exerciseData Dane ćwiczenia
     */
    void startGame(const QString& gameId, const tab::ExerciseData& exerciseData, bool forOutline = false, bool lesson = false);

    /**
     * @brief Zatrzymuje bieżącą grę
     */
    void stopGame();

public slots:
    /**
     * @brief Rozpoczyna zbieranie danych
     */
    void startDataCollection();

    /**
     * @brief Zatrzymuje zbieranie danych
     */
    void stopDataCollection();

    /**
     * @brief Otwiera zabezpieczony reset sesji pomiarowej (zgodność API)
     */
    void clearGraph();

    /**
     * @brief Eksportuje dane do pliku CSV
     */
    void exportData();

    /**
     * @brief Otwiera dialog konfiguracji
     */
    void openConfiguration();

    /**
     * @brief Wyświetla informacje o aplikacji
     */
    void showAbout();

    /**
     * @brief Dodaje wiadomość do terminala debugowania
     * @param message Wiadomość do wyświetlenia
     * @param type Typ wiadomości (info, error, warning, data)
     */
    void addDebugMessage(const QString& message, const QString& type = "INFO");

    /**
     * @brief Czyści terminal debugowania
     */
    void clearDebugTerminal();

signals:
    /**
     * @brief Sygnał emitowany gdy rozpoczęto zbieranie danych
     */
    void dataCollectionStarted();

    /**
     * @brief Sygnał emitowany gdy zatrzymano zbieranie danych
     */
    void dataCollectionStopped();

    /**
     * @brief Sygnał emitowany przy zmianie częstotliwości próbkowania
     */
    void samplingRateChanged(int rate);

    /**
     * @brief Sygnał emitowany przy zmianie zakresu wykresu
     */
    void graphDurationChanged(int seconds);

    /**
     * @brief Sygnał emitowany przy przełączeniu autoskalowania
     */
    void autoScaleToggled(bool enabled);

protected:
    void closeEvent(QCloseEvent *event) override;
    void changeEvent(QEvent* event) override;

private slots:
    void onSamplingRateChanged(int rate);
    void onGraphDurationChanged(int seconds);
    void onAutoScaleToggled(bool enabled);
    void showSettingsDialog();
    void refreshSerialPorts();
    void toggleSerialConnection();

private:
    void setupUI();
    void setupMenuBar();
    void applyNavigationStyle(bool comfortable);
    void updateDeviceControls();
    void applyDeviceDiscoveryPreference(bool enabled);
    void setupStatusBar();
    void setupCentralWidget();
    void setupTabs();
    void setupControlPanel();
    void setupDebugTerminal();
    void createConnections();
    void loadSettings();
    void saveSettings();
    
    // Obsługa gier
    void createGameArea();
    void loadGame(const QString& gameId);
    void onGameFinished(int score);
    void enqueueGameSensorInput(double value, std::uint64_t arrivalNs, bool valid);
    void drainGameSensorInputs();
    void forwardSensorToGame(double value, std::uint64_t arrivalNs, bool valid);
    void armGameSignalWatchdog();
    void pauseGameForSignalLoss();
    void setOutlineGamePaused(bool paused);

    // Widgety główne
    GraphWidget* m_graphWidget;
    QWidget* m_centralWidget;
    QTabWidget* m_tabWidget;
    
    // Zakładki
    tab::PatientTab* m_patientTab;
    tab::MeasurementTab* m_measurementTab;
    tab::OutlineTab* m_outlineTab;
    tab::TrainingTab* m_trainingTab;
    tab::DebugTab* m_debugTab;
    
    // Obszar gry
    QStackedWidget* m_gameStack;
    games::GameEngine* m_currentGame;
    bool m_currentGameFromOutline{false};
    bool m_gameSignalLost{false};
    QDialog* m_gameWindow;
    QLabel* m_gameSignalStatus{nullptr};
    QProgressBar* m_practiceForce{nullptr};
    QTimer m_gameSignalTimer;
    games::GameSignalWatchdog m_gameSignalWatchdog;
    
    // Elementy panelu sterowania
    
    QLabel* m_statusLabel;
    QLabel* m_dashboardConnectionValue;
    QLabel* m_dashboardForceValue;
    QLabel* m_dashboardMeasurementValue;
    
    QComboBox* m_devicePortCombo;
    QPushButton* m_connectDeviceButton;
    QPushButton* m_scanPortsButton{nullptr};
    QTimer* m_serialScanTimer{nullptr};
    QCheckBox* m_autoScanPortsCheck{nullptr};
    bool m_autoScanPorts{true};
    
    // Timer do aktualizacji UI
    
    // Dialog ustawień
    QDialog* m_settingsWidget;
    QComboBox* m_navigationDensityCombo{nullptr};
    QComboBox* m_navigationThemeCombo{nullptr};
    QString m_navigationTheme{QStringLiteral("light")};
    bool m_comfortableNavigation{false};
    
    // Stan aplikacji
    bool m_isCollectingData;
    bool m_isConnected;
    QString m_currentDevice;
    
    // Akcje menu
    QAction* m_actionExit;
    QAction* m_actionConfig;
    QAction* m_actionAbout;
    QAction* m_actionFullscreen{nullptr};
    
    // Grupy ustawień w panelu sterowania
    QGroupBox* m_actionsGroup;
    QGroupBox* m_settingsGroup;
    
    // Debug terminal
    QTextEdit* m_debugTerminal;
    int m_debugMaxLines;
    
    // Połączenie szeregowe z Arduino - współdzielone między zakładkami
    std::shared_ptr<sensor::SerialCommunication> m_serialPort;
    sensor::SerialCommunication::CallbackToken m_serialConnectionCallbackToken = 0;
    biofeedback::measurement::MeasurementEngine::CallbackToken m_gameMeasurementCallbackToken = 0;
    // Latest-value mailbox: game control should react to the newest sensor
    // value instead of replaying stale samples from a GUI backlog.
    struct GamePoint { double value; std::uint64_t time; };
    std::deque<GamePoint> m_recentInputs;
    double m_gameReferenceN{150.0};
    std::mutex m_gameInputQueueMutex;
    double m_pendingGameSensorInput{0.0};
    std::uint64_t m_pendingGameSensorArrivalNs{0};
    bool m_pendingGameSensorValid{false};
    // Invalid frames cannot disappear behind a newer valid value in the mailbox.
    bool m_gameInvalidInputAvailable{false};
    std::uint64_t m_pendingGameInvalidArrivalNs{0};
    bool m_gameSensorInputAvailable{false};
    bool m_gameInputDrainScheduled{false};
};

} // namespace gui

#endif // GUI_MAINWINDOW_HPP
