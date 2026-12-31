#ifndef GAMES_GAMEENGINE_HPP
#define GAMES_GAMEENGINE_HPP

#include <QWidget>
#include "games/StoryRoute.hpp"
#include "games/StageObstacle.hpp"
#include "games/GameVisualPolicy.hpp"
#include <QPixmap>
#include <QFont>
#include <QColor>
#include <vector>
#include <functional>
#include <QTimer>
#include <QElapsedTimer>
#include <QString>
#include <atomic>
#include <mutex>
#include <array>
#include <chrono>
#include "core/DebugManager.hpp"

namespace games {

/**
 * @class GameEngine
 * @brief Abstrakcyjna klasa bazowa dla wszystkich gier w aplikacji Biofeedback
 * 
 * GameEngine definiuje wspólny interfejs dla wszystkich gier:
 * - Zarządzanie stanem gry (start, stop, pauza)
 * - Obsługa sygnałów wejściowych z sensorów
 * - Renderowanie widoku gry
 * - Zliczanie wyników i statystyk
 * 
 * Każda gra dziedzicząca po GameEngine musi zaimplementować:
 * - initialize() - inicjalizacja specyficzna dla gry
 * - update() - aktualizacja logiki gry w każdej klatce
 * - render() - renderowanie stanu gry
 * - handleInput() - obsługa wejścia z sensora
 */
class GameEngine : public QWidget
{
    Q_OBJECT

public:
    explicit GameEngine(QWidget *parent = nullptr);
    // Destruction cancels pending input silently. Call stop() explicitly to
    // deliver the final result while the derived object is still alive.
    ~GameEngine() override;

    /**
     * @brief Rozpoczyna grę
     * Inicjalizuje stan gry i uruchamia pętlę gry
     */
    virtual void start();

    /**
     * @brief Zatrzymuje grę
     * Zatrzymuje pętlę gry i czyści zasoby
     */
    virtual void stop();

    /**
     * @brief Pauzuje grę
     * Tymczasowo zatrzymuje aktualizację gry
     */
    virtual void pause();

    /**
     * @brief Wznawia grę z pauzy
     */
    virtual void resume();

    /**
     * @brief Sprawdza czy gra jest aktywna
     * @return true jeśli gra trwa
     */
    enum class SessionState { Ready, Running, Paused, Completed, Lost, Interrupted };
    SessionState sessionState() const {
        return m_isRunning ? (m_isPaused ? SessionState::Paused : SessionState::Running) : m_result;
    }
    bool isRunning() const;
    // GUI owners pass validated timestamps from the same monotonic SI stream.
    void handleTimedInput(double value, quint64 arrivalNs);
    void startLesson(const QString& id);
    void skipLesson();
    void prepareObstacle(const QString& game, int stage);
    bool obstacleActive() const { return m_gate.course && !m_gate.done(); }
    void showPrologue(const QString& game, int stage);
    void skipPrologue() { m_intro = nullptr; }
    bool showingPrologue() const { return m_intro != nullptr; }
    void celebrateMedal() { m_medalReward = true; m_rewardTime.start(); }
    bool inLesson() const { return m_lesson.mission != nullptr; }

    /**
     * @brief Sprawdza czy gra jest spauzowana
     * @return true jeśli gra jest spauzowana
     */
    bool isPaused() const;

    /**
     * @brief Pobiera aktualny wynik
     * @return Aktualny wynik gracza
     */
    int getScore() const;

    /**
     * @brief Pobiera nazwę gry
     * @return Nazwa gry jako QString
     */
    virtual QString gameName() const = 0;

    /**
     * @brief Resetuje stan gry do początkowego
     */
    virtual void reset();

    /**
     * @brief Pobiera statystyki gry jako string
     * @return String zawierający statystyki (wynik, czas gry, błędy)
     */
    QString getGameStats() const;

    /**
     * @brief Resetuje liczniki statystyk
     */
    void resetGameStats();

signals:
    /**
     * @brief Sygnał emitowany gdy gra się rozpoczyna
     */
    void gameStarted();
    void lessonEnded();
    void soundCue(int hz);

    /**
     * @brief Sygnał emitowany gdy gra się kończy
     * @param score Końcowy wynik
     */
    void gameEnded(int score);

    /**
     * @brief Sygnał emitowany gdy wynik ulega zmianie
     * @param score Nowy wynik
     */
    void scoreChanged(int score);

    /**
     * @brief Sygnał emitowany gdy gra jest pauzowana
     */
    void gamePaused();

    /**
     * @brief Sygnał emitowany gdy gra jest wznawiana
     */
    void gameResumed();

public slots:
    /**
     * @brief Główna pętla aktualizacji gry
     * Wywoływana okresowo przez QTimer
     */
    virtual void gameLoop();

    /**
     * @brief Obsługuje dane wejściowe z sensora
     * @param value Wartość odczytana z sensora (np. siła nacisku)
     */
    virtual void handleSensorInput(double value);

protected:
    /**
     * @brief Inicjalizuje specyficzne elementy gry
     * Do zaimplementowania w klasach pochodnych
     */
    virtual void initialize() = 0;

    /**
     * @brief Aktualizuje logikę gry
     * Do zaimplementowania w klasach pochodnych
     * @param deltaTime Czas jaki upłynął od ostatniej klatki (w sekundach)
     */
    virtual void update(double deltaTime) = 0;

    /**
     * @brief Renderuje stan gry
     * Do zaimplementowania w klasach pochodnych
     * @param painter Obiekt QPainter używany do rysowania
     */
    virtual void render(QPainter& painter) = 0;

    // Called by the presentation layer with the fraction remaining between
    // fixed simulation states. Games opt in by interpolating their own state.
    virtual void renderInterpolated(QPainter& painter, double alpha);
    // Shared instrumentation for base and custom running-game paint events.
    void renderMeasured(QPainter& painter, double alpha);

    static constexpr double kFixedSimulationStepSeconds = 1.0 / 240.0;
    // Standard accumulator interpolation blends adjacent 240 Hz simulation
    // states smoothly at the presentation cadence, without jumping ahead.
    double renderInterpolationAlpha() const { return m_renderInterpolationAlpha; }

    /**
     * @brief Obsługuje wejście specyficzne dla gry
     * Do zaimplementowania w klasach pochodnych
     * @param value Wartość wejściowa
     * @return true jeśli wejście zostało obsłużone
     */
    virtual bool handleInput(double value) = 0;

    /**
     * @brief Ustawia wynik gry
     * @param score Nowy wynik
     */
    void setScore(int score);

    /**
     * @brief Zwiększa wynik o podaną wartość
     * @param points Liczba punktów do dodania
     */
    void addScore(int points);

    /**
     * @brief Paint event - wywoływany przy repaint
     */
    void paintEvent(QPaintEvent* event) override;

    /**
     * @brief Resize event - wywoływany przy zmianie rozmiaru
     */
    void resizeEvent(QResizeEvent* event) override;

protected:
    // Stan gry
    void beginGesture() { m_gestureStartNs = m_arrivalNs; }
    double gestureSeconds(double simulated) const {
        if (!m_gestureStartNs || !m_arrivalNs) return simulated;
        return m_arrivalNs > m_gestureStartNs ? double(m_arrivalNs - m_gestureStartNs) / 1e9 : 0.0;
    }
    quint64 m_arrivalNs{0}, m_gestureStartNs{0};
    void finishSession(bool success);
    QString endHeading() const;
    SessionState m_result{SessionState::Ready};
    bool m_finished{false};
    bool m_isRunning;
    bool m_isPaused;
    
    // Wynik
    int m_score;
    
    // Timer do pętli gry
    QTimer* m_gameTimer;
    
    // Monotonic timestamp of the last simulation pump, in nanoseconds.
    qint64 m_lastFrameTime;
    QElapsedTimer m_monotonicClock;
    qint64 m_accumulatedSessionMs;
    double m_simulationAccumulator;
    double m_renderInterpolationAlpha;
    
    // Set during construction only for games that latch short edges.
    bool m_bufferEdges{false};
    // Opt in only for games whose full running scene is in renderInterpolated.
    void drawHud(QPainter&, const QRectF&, int flags, const QString&, bool secondary = false);
    void drawHud(QPainter&, int x, int y, const QString&, bool secondary = false);
    QPointF blendPosition(const QPointF& from, const QPointF& to, double alpha) const
    {
        const auto point = visual::interpolate(from.x(), from.y(), to.x(), to.y(), alpha, m_vectorWaves);
        return QPointF(point.x, point.y);
    }
    void drawBackdrop(QPainter& painter, const QString& id,
                      const std::function<void(QPainter&)>& paint);
    bool vectorWaves() const { return m_vectorWaves; }
    std::vector<double> m_waveSamples;
    LiveHazard m_live;
    double surge() const { return m_live.power(); }
    enum class Atmosphere { Dust, Sea, Stars, Hills, Quiet };
    void drawAtmosphere(QPainter&, Atmosphere, QRectF field = {}, QPointF focus = QPointF(.5,.5));
    double m_sceneSeconds = 0;
    QPointF m_lightFocus{.5,.5};
    bool drawGpuObject(QPainter&, QPointF center, double radius, QColor tint,
                       bool crystal, double rotation = 0);
    int graphicsReduction() const { return m_graphicsReduction; }
    void enableGlPresentation();
    bool glSceneVisible() const {
        return m_isRunning && m_glSurface && m_glSurface->isVisible();
    }
    // Explicit redraws (settings, pause) must reach the visible surface even
    // when the simulation timer is stopped or its frame slot is occupied.
    void refreshScene();
    // One request per wall-clock slot. Skip missed slots after stalls.
    static bool frameDue(qint64 ns, int fps, qint64& lastSlot)
    {
        if (fps <= 0) return true;
        constexpr qint64 second = 1000000000;
        const qint64 slot = (ns / second) * fps + (ns % second) * fps / second;
        if (slot == lastSlot) return false;
        lastSlot = slot;
        return true;
    }

    StageObstacle m_gate{nullptr,0};
    const Story* m_intro{nullptr};
    int m_introStage{0};
    double m_introTime{0};
    Rehearsal m_lesson;
    QElapsedTimer m_rewardTime;
    bool m_medalReward{false};
    quint64 m_frameCount;
    quint64 m_renderFrameCount{0};
    quint64 m_timerPumpCount{0};
    quint64 m_discardedCatchupSteps{0};
    qint64 m_renderTotalNs{0};
    qint64 m_renderMaxNs{0};
    qint64 m_simulationTotalNs{0};
    qint64 m_simulationMaxNs{0};
    // Sum of wall time deliberately excluded by the fixed-step stall cap.
    double m_clampedSeconds{0.0};
    quint64 m_invalidInputCount;
    quint64 m_rejectedInputCount{0};
    std::atomic<quint64> m_pendingInvalidInputCount{0};

    // Coalesce high-rate worker-thread sensor callbacks into one GUI dispatch.
    // The generation invalidates callbacks queued before stop/reset.
    std::atomic<double> m_pendingSensorValue{0.0};
    std::atomic_bool m_pendingSensorValueAvailable{false};
    std::atomic_bool m_sensorDispatchQueued{false};
    std::atomic<quint64> m_sensorDispatchGeneration{0};

private:
    struct Sample { double value; std::chrono::steady_clock::time_point at; };
    struct Burst {
        std::array<Sample, 32> data;
        unsigned head{0}, count{0};
        void push(double value) {
            data[(head + count) % data.size()] = {value, std::chrono::steady_clock::now()};
            if (count < data.size()) ++count;
            else head = (head + 1) % data.size();
        }
    };
    Burst m_burst{};
    void requestGameFrame();
    class GlSurface;
    void prepareGlSurface();
    quint64 m_glSwaps{0};
    QWidget* m_glSurface{nullptr};
    QString m_glState{QStringLiteral("disabled")};
    QString m_expectedRenderer;
    QString m_glRenderer{QStringLiteral("unknown")};
    void disableGlSurface();
    QString m_paintEngine{QStringLiteral("unknown")};
    void sampleGraphicsTemperature();
    void updateGraphicsLevel();
    int m_heatLevel{0}, m_loadLevel{0}, m_windowFrames{0};
    qint64 m_windowNs{0};
    bool m_vectorWaves{false}, m_cacheHud{false};
    struct LabelTexture {
        QPixmap cachedTexture;
        QString cachedText;
        QFont cachedFont;
        QColor cachedColor;
        QRectF cachedBox;
        QRect cachedBounds;
        Qt::LayoutDirection cachedDirection{Qt::LeftToRight};
        int cachedFlags{0}, cachedHints{0};
    } m_labels[2];
    quint64 m_labelHits{0}, m_backdropHits{0};
    QString m_temperaturePath;
    bool m_adaptiveGraphics{false};
    bool m_monitorTemperature{false};
    int m_cpuMilliC{-1};
    int m_profileReduction{0};
    int m_graphicsReduction{0};
    qint64 m_nextTemperatureNs{0};
    int m_requestFps{0};
    qint64 m_lastRequestSlot{-1};
    quint64 m_frameRequests{0};
    quint64 m_suppressedRequests{0};
    // GUI-thread revision: an interrupted pump must not mutate reset timing state.
    quint64 m_simulationRevision{0};
    // Protect admission and generation changes as a single transaction.
    std::mutex m_sensorMailboxMutex;
    bool m_acceptSensorInput{false};
    void setSensorAdmission(bool enabled);
    // GUI-thread delivery does not invalidate newer worker samples.
    void deliverSensorInput(double value);

protected:

    // Wartość wejściowa z sensora
    double m_sensorValue;
};

} // namespace games

#endif // GAMES_GAMEENGINE_HPP
