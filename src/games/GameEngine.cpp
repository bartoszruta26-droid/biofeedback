#include <QSettings>
#include "games/GameEngine.hpp"
#include "games/ArcadeFeedback.hpp"
#include "games/GameVisualPolicy.hpp"
#include <QDir>
#include <QPainter>
#include <QFontMetricsF>
#include <QPixmapCache>
#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSysInfo>
#include <QVariant>
#include <QPaintEngine>
#include <QGuiApplication>
#ifndef QT_NO_OPENGL
#include <QOpenGLWidget>
#include <QDebug>
#include "games/ArcadeGpu.hpp"
#include <QOpenGLFunctions>
#include <QOpenGLContext>
#endif
#include <QPaintEvent>
#include <QResizeEvent>
#include <QThread>
#include <QMetaObject>
#include <QPointer>
#include <cmath>
#include <limits>

namespace games {

#ifndef QT_NO_OPENGL
class GameEngine::GlSurface final : public QOpenGLWidget {
    GameEngine& game;
    bool painted{false};
public:
    std::unique_ptr<ArcadeGpu> effects;
    ~GlSurface() override {
        if (context()) disconnect(context(),nullptr,this,nullptr);
        releaseEffects();
    }
    void releaseEffects() {
        if (!effects) return;
        makeCurrent();
        effects.reset();
        doneCurrent();
    }
    explicit GlSurface(GameEngine& owner) : QOpenGLWidget(&owner), game(owner) {
        setObjectName(QStringLiteral("biofeedbackGlScene"));
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setFocusPolicy(Qt::NoFocus);
        connect(this, &QOpenGLWidget::frameSwapped, this, [this] {
            if (painted && game.m_glSurface == this && game.isRunning() && isVisible())
                ++game.m_glSwaps;
        });
        hide();
    }
protected:
    void showEvent(QShowEvent* event) override {
        painted = false;
        QOpenGLWidget::showEvent(event);
        QTimer::singleShot(1000, this, [this] {
            if (isVisible() && !painted) game.disableGlSurface();
        });
    }
    void initializeGL() override {
        connect(context(), &QOpenGLContext::aboutToBeDestroyed, this,
                &GlSurface::releaseEffects, Qt::DirectConnection);
        if (!qEnvironmentVariableIsSet("BIOFEEDBACK_DISABLE_SHADERS")) {
            effects.reset(new ArcadeGpu);
            if (!effects->initialize()) effects.reset();
        }
        setProperty("arcadeShaders",bool(effects));
        const auto* name = context()->functions()->glGetString(GL_RENDERER);
        game.m_glRenderer = name ? QString::fromLatin1(reinterpret_cast<const char*>(name))
                                      .replace(';', ',') : QStringLiteral("unknown");
        qInfo() << "Arcade OpenGL" << game.m_glRenderer << "shaders" << bool(effects);
    }
    void paintGL() override {
        if (!game.isRunning() || game.m_glSurface != this) return;
        if (!game.m_expectedRenderer.isEmpty() && game.m_glRenderer != game.m_expectedRenderer) {
            QTimer::singleShot(0, this, [this] { game.disableGlSurface(); });
            return;
        }
        QPainter painter(this);
        if (!painter.isActive()) {
            QTimer::singleShot(0, this, [this] { game.disableGlSurface(); });
            return;
        }
        painter.setRenderHint(QPainter::TextAntialiasing, false);
        game.renderMeasured(painter, game.renderInterpolationAlpha());
        painted = true;
        game.m_glState = QStringLiteral("active");
    }
};
#endif

// Automatic selection requires a local V3D report and a matching scene.
static QString measuredRenderer(const QWidget& scene)
{
    const QString id = scene.property("biofeedbackGameId").toString();
    const QString path = qEnvironmentVariable("BIOFEEDBACK_GL_PROFILE");
    if (id.isEmpty() || path.isEmpty() || !QFileInfo(path).isFile()) return {};
    QFile file(path);
    constexpr int limit = 1024 * 1024;
    if (!file.open(QIODevice::ReadOnly)) return {};
    const auto data = file.read(limit + 1);
    if (data.size() > limit) return {};
    const auto profile = QJsonDocument::fromJson(data).object().value("profile").toObject();
    const auto created = profile.value("created").toDouble();
    const auto now = QDateTime::currentSecsSinceEpoch();
    if (profile.value("schema").toInt() != 1 || created > now || now - created > 7 * 86400 ||
        profile.value("host").toString() != QSysInfo::machineHostName()) return {};
    const auto entry = profile.value("games").toObject().value(id).toObject();
    if (entry.value("backend").toString() != QStringLiteral("gl") ||
        entry.value("qt").toString() != QString::fromLatin1(qVersion()) ||
        entry.value("platform").toString() != QGuiApplication::platformName() ||
        entry.value("width").toInt() != scene.width() || entry.value("height").toInt() != scene.height() ||
        !qFuzzyCompare(entry.value("dpr").toDouble(), double(scene.devicePixelRatioF()))) return {};
    const auto renderer = entry.value("renderer").toString();
    return renderer.startsWith(QStringLiteral("V3D"), Qt::CaseInsensitive) ? renderer : QString();
}

void GameEngine::enableGlPresentation()
{
    if (m_glSurface) return;
    const auto mode = qgetenv("BIOFEEDBACK_GAME_GL");
    if (mode == "auto" || (mode.isNull() && !qgetenv("BIOFEEDBACK_GL_PROFILE").isEmpty()))
        m_glState = QStringLiteral("auto");
    else if (mode == "1")
        m_glState = QStringLiteral("requested");
}

void GameEngine::prepareGlSurface()
{
    if (m_glState == QStringLiteral("auto")) {
        m_expectedRenderer = measuredRenderer(*this);
        m_glState = m_expectedRenderer.isEmpty() ? QStringLiteral("raster") : QStringLiteral("requested");
    }
    if (m_glState != QStringLiteral("requested")) return;
    m_glState = QStringLiteral("fallback");
#ifndef QT_NO_OPENGL
    const auto platform = QGuiApplication::platformName();
    if (platform == QStringLiteral("offscreen") || platform == QStringLiteral("minimal")) return;
    QOpenGLContext probe;
    if (!probe.create() || !probe.isValid()) return;
    m_glSurface = new GlSurface(*this);
    m_glState = QStringLiteral("ready");
#endif
}

void GameEngine::disableGlSurface()
{
    if (!m_glSurface) return;
    auto* surface = m_glSurface;
    m_glSurface = nullptr;
    m_glState = QStringLiteral("fallback");
    surface->hide();
    surface->deleteLater();
    QWidget::update();
}

GameEngine::GameEngine(QWidget *parent)
    : QWidget(parent)
    , m_isRunning(false)
    , m_isPaused(false)
    , m_score(0)
    , m_gameTimer(new QTimer(this))
    , m_lastFrameTime(0)
    , m_accumulatedSessionMs(0)
    , m_simulationAccumulator(0.0)
    , m_renderInterpolationAlpha(0.0)
    , m_frameCount(0)
    , m_invalidInputCount(0)
    , m_sensorValue(0.0)
{
    // A profile sets the initial detail budget. Load and heat may lower it.
    auto profile = qgetenv("BIOFEEDBACK_GRAPHICS_PROFILE");
    if (profile.isNull() && !qEnvironmentVariableIsSet("BIOFEEDBACK_TEST_SCENES"))
        profile = QSettings("Biofeedback","Biofeedback").value("games/display/profile").toByteArray();
    if (profile == "performance") {
        m_profileReduction = 2;
        m_requestFps = 30;
    } else if (profile == "balanced") {
        m_profileReduction = 1;
        m_requestFps = 60;
    } else if (profile == "quality") {
        m_requestFps = 120;
    }
    m_graphicsReduction = m_profileReduction;
    const int fps = qEnvironmentVariableIntValue("BIOFEEDBACK_GAME_FPS");
    if (fps == 30 || fps == 60 || fps == 90 || fps == 120)
        m_requestFps = fps;
    // Every game paints an opaque full-frame background. Let Qt skip the
    // implicit background erase and compositor blending for this widget.
    setAttribute(Qt::WA_OpaquePaintEvent, true);
    setAttribute(Qt::WA_NoSystemBackground, true);
    setAutoFillBackground(false);

    m_cacheHud = qgetenv("BIOFEEDBACK_CACHE_HUD") == "1";
#if defined(__aarch64__) && defined(__ARM_NEON) && (defined(__GNUC__) || defined(__clang__))
    m_vectorWaves = qgetenv("BIOFEEDBACK_NEON") == "1";
#endif
    const auto adaptive = qgetenv("BIOFEEDBACK_ADAPTIVE_GRAPHICS");
    m_adaptiveGraphics = adaptive == "1" || (adaptive.isNull() &&
        (profile == "performance" || profile == "balanced" || profile == "quality"));
    m_monitorTemperature = m_adaptiveGraphics || qgetenv("BIOFEEDBACK_MONITOR_TEMP") == "1";
    m_gameTimer->setInterval(4);
    m_gameTimer->setTimerType(Qt::PreciseTimer);
    
    // Połączenie timera z pętlą gry
    connect(m_gameTimer, &QTimer::timeout, this, &GameEngine::gameLoop);
    
    // Ustawienie fokusa dla obsługi klawiatury
    setFocusPolicy(Qt::NoFocus);
    
}

GameEngine::~GameEngine()
{
    // Derived members have already been destroyed. Do not emit gameEnded or
    // invoke any application callback from this base destructor. Owners must
    // stop explicitly while the full game object is still alive.
    setSensorAdmission(false);
    m_gameTimer->stop();
    m_monotonicClock.invalidate();
    m_isRunning = false;
    m_isPaused = false;
}

void GameEngine::start()
{
    if (m_isRunning) {
        if (m_isPaused)
            resume();
        return;
    }

    // Reset stanu gry
    reset();
    
    // reset() initializes the derived game state after clearing the base state.
    // Keep initialization in one place to avoid running it twice on start().
    
    // Do not probe a GL context for games that never start.
    prepareGlSurface();
    // Aktualizacja stanu
    m_isRunning = true;
    m_isPaused = false;
    setSensorAdmission(true);
    m_lastFrameTime = 0;
    m_simulationAccumulator = 0.0;
    
    if (m_glSurface) {
        m_glSurface->setGeometry(rect());
        m_glSurface->show();
    }
    m_monotonicClock.start();
    // Uruchomienie timera
    m_gameTimer->start();
    
    // Emisja sygnału
    emit gameStarted();
}

QString GameEngine::endHeading() const
{
    switch (m_result) {
    case SessionState::Completed: return tr("Gra ukończona");
    case SessionState::Lost: return tr("Przegrana");
    case SessionState::Interrupted: return tr("Gra przerwana");
    default: return tr("Koniec gry");
    }
}

void GameEngine::finishSession(bool success)
{
    if (!m_isRunning) return;
    m_result = success ? SessionState::Completed : SessionState::Lost;
    stop();
}

void GameEngine::stop()
{
    if (!m_isRunning) {
        return; // Gra nie jest aktywna
    }

    // Invalidate callbacks already queued for this session before clearing
    // the mailbox. The GUI lambda checks this generation before consuming it.
    setSensorAdmission(false);
    
    // Zatrzymanie timera
    m_gameTimer->stop();
    if (m_monotonicClock.isValid()) {
        m_accumulatedSessionMs += m_monotonicClock.elapsed();
        m_monotonicClock.invalidate();
    }
    
    // Aktualizacja stanu
    m_isRunning = false;
    m_isPaused = false;
    
    // Emisja sygnału z końcowym wynikiem
    if (m_glSurface) {
        m_glSurface->hide();
        m_glState = QStringLiteral("ready");
        QWidget::update();
    }
    if (m_result == SessionState::Ready) m_result = SessionState::Interrupted;
    m_finished = true;
    QWidget::update();
    emit gameEnded(m_score);
}

void GameEngine::pause()
{
    if (!m_isRunning || m_isPaused) {
        return; // Gra nie trwa lub jest już spauzowana
    }
    
    // Zatrzymanie timera
    m_gameTimer->stop();
    if (m_monotonicClock.isValid()) {
        m_accumulatedSessionMs += m_monotonicClock.elapsed();
        m_monotonicClock.invalidate();
    }
    
    // Aktualizacja stanu
    setSensorAdmission(false);
    m_gestureStartNs = 0;
    if (obstacleActive()) m_gate.pause();
    m_lesson.last = m_lesson.since = 0;
    m_lesson.fraction = 0;
    m_isPaused = true;
    
    // Emisja sygnału
    refreshScene();
    emit gamePaused();
}

void GameEngine::resume()
{
    if (!m_isRunning || !m_isPaused) {
        return; // Gra nie trwa lub nie jest spauzowana
    }
    
    m_lastRequestSlot = -1;
    ++m_simulationRevision;
    // Aktualizacja czasu ostatniej klatki
    m_monotonicClock.start();
    m_lastFrameTime = 0;
    m_simulationAccumulator = 0.0;
    m_renderInterpolationAlpha = 0.0;
    
    // Wznowienie timera
    m_gameTimer->start();
    
    // Aktualizacja stanu
    m_isPaused = false;
    setSensorAdmission(true);
    
    // Emisja sygnału
    emit gameResumed();
}

bool GameEngine::isRunning() const
{
    return m_isRunning;
}

bool GameEngine::isPaused() const
{
    return m_isPaused;
}

int GameEngine::getScore() const
{
    return m_score;
}

QString GameEngine::getGameStats() const
{
    qint64 elapsed = m_accumulatedSessionMs;
    if (m_monotonicClock.isValid())
        elapsed += m_monotonicClock.elapsed();
    const QString state = !m_isRunning ? QStringLiteral("stopped")
        : (m_isPaused ? QStringLiteral("paused") : QStringLiteral("running"));
    return QStringLiteral("game=%1; state=%2; score=%3; elapsed_ms=%4; frames=%5; invalid_inputs=%6; rejected_inputs=%7; simulation_ms=%8; clamped_ms=%9; render_frames=%10; timer_pumps=%11; discarded_catchup_steps=%12; render_total_ns=%13; render_max_ns=%14; simulation_total_ns=%15; simulation_max_ns=%16; simulation_steps=%5; render_avg_ns=%17; simulation_avg_ns=%18; simulation_step_avg_ns=%19; request_fps=%20; frame_requests=%21; suppressed_requests=%22; paint_engine=%23; gl_state=%24; gl_swaps=%25; cpu_millic=%26; graphics_reduction=%27; effective_fps=%28; hud_hits=%29; load_level=%30; backdrop_hits=%31; gl_renderer=%32")
        .arg(gameName()).arg(state).arg(m_score).arg(elapsed)
        .arg(static_cast<qulonglong>(m_frameCount))
        .arg(static_cast<qulonglong>(m_invalidInputCount))
        .arg(static_cast<qulonglong>(m_rejectedInputCount))
        .arg(static_cast<qint64>(m_frameCount * kFixedSimulationStepSeconds * 1000.0))
        .arg(static_cast<qint64>(m_clampedSeconds * 1000.0))
        .arg(m_renderFrameCount).arg(m_timerPumpCount).arg(m_discardedCatchupSteps)
        .arg(m_renderTotalNs).arg(m_renderMaxNs)
        .arg(m_simulationTotalNs).arg(m_simulationMaxNs)
        .arg(m_renderFrameCount > 0 ? m_renderTotalNs / static_cast<qint64>(m_renderFrameCount) : 0)
        .arg(m_timerPumpCount > 0 ? m_simulationTotalNs / static_cast<qint64>(m_timerPumpCount) : 0)
        .arg(m_frameCount ? m_simulationTotalNs / static_cast<qint64>(m_frameCount) : 0)
        .arg(m_requestFps).arg(m_frameRequests).arg(m_suppressedRequests).arg(m_paintEngine).arg(m_glState).arg(m_glSwaps)
        .arg(m_cpuMilliC).arg(m_graphicsReduction)
        .arg(visual::effectiveFps(m_requestFps, m_graphicsReduction)).arg(m_labelHits).arg(m_loadLevel).arg(m_backdropHits).arg(m_glRenderer);
}

void GameEngine::resetGameStats()
{
    ++m_simulationRevision;
    setScore(0);
    m_accumulatedSessionMs = 0;
    m_frameCount = 0;
    m_lastRequestSlot = -1;
    m_frameRequests = 0;
    m_suppressedRequests = 0;
    m_labelHits = m_backdropHits = 0;
    m_loadLevel = m_windowFrames = 0;
    m_windowNs = 0;
    updateGraphicsLevel();
    m_renderFrameCount = 0;
    m_glSwaps = 0;
    m_timerPumpCount = 0;
    m_discardedCatchupSteps = 0;
    m_renderTotalNs = 0;
    m_renderMaxNs = 0;
    m_simulationTotalNs = 0;
    m_simulationMaxNs = 0;
    m_clampedSeconds = 0.0;
    m_invalidInputCount = 0;
    m_rejectedInputCount = 0;
    m_pendingInvalidInputCount.store(0, std::memory_order_relaxed);
    if (m_isRunning && !m_isPaused) {
        m_monotonicClock.restart();
        m_lastFrameTime = 0;
        m_simulationAccumulator = 0.0;
        m_renderInterpolationAlpha = 0.0;
    } else {
        m_monotonicClock.invalidate();
    }
}

void GameEngine::reset()
{
    ++m_simulationRevision;
    // Invalidate queued sensor callbacks from any previous game instance.
    setSensorAdmission(false);

    // Zatrzymanie gry
    m_gameTimer->stop();
    
    // Reset stanu
    m_isRunning = false;
    m_isPaused = false;
    if (m_glSurface) {
        m_glSurface->hide();
        m_glState = QStringLiteral("ready");
    }
    m_paintEngine = QStringLiteral("unknown");
    m_gestureStartNs = 0;
    skipPrologue();
    m_gate = {nullptr,0};
    m_sceneSeconds = 0;
    m_live = {};
    m_lesson = {};
    m_rewardTime.invalidate();
    m_result = SessionState::Ready;
    m_finished = false;
    const int previousScore = m_score;
    m_score = 0;
    m_sensorValue = 0.0;
    m_accumulatedSessionMs = 0;
    m_monotonicClock.invalidate();
    m_lastFrameTime = 0;
    m_simulationAccumulator = 0.0;
    m_renderInterpolationAlpha = 0.0;
    m_frameCount = 0;
    m_lastRequestSlot = -1;
    m_frameRequests = 0;
    m_suppressedRequests = 0;
    m_labelHits = m_backdropHits = 0;
    m_loadLevel = m_windowFrames = 0;
    m_windowNs = 0;
    updateGraphicsLevel();
    m_renderFrameCount = 0;
    m_glSwaps = 0;
    m_timerPumpCount = 0;
    m_discardedCatchupSteps = 0;
    m_renderTotalNs = 0;
    m_renderMaxNs = 0;
    m_simulationTotalNs = 0;
    m_simulationMaxNs = 0;
    m_clampedSeconds = 0.0;
    m_invalidInputCount = 0;
    m_rejectedInputCount = 0;
    m_pendingInvalidInputCount.store(0, std::memory_order_relaxed);
    
    // Rebuild the derived game's state as part of the public reset contract.
    // start() delegates here too, so each new session is initialized exactly once.
    initialize();
    // Emit only after base and derived state agree; no event for an unchanged score.
    if (previousScore != 0 && m_score == 0) emit scoreChanged(0);

    // Wymuszenie odświeżenia widoku
    QWidget::update();
}

void GameEngine::gameLoop()
{
    if (!m_isRunning || m_isPaused) {
        return;
    }
    
    // Use nanosecond monotonic time: millisecond quantization causes visible
    // cadence jitter at 90/120 Hz, especially when 8 ms timer ticks alternate.
    const qint64 currentTime = m_monotonicClock.nsecsElapsed();
    if (m_monitorTemperature && (m_lastFrameTime == 0 || currentTime >= m_nextTemperatureNs)) {
        m_nextTemperatureNs = currentTime + 2000000000LL;
        sampleGraphicsTemperature();
    }
    double deltaTime = static_cast<double>(currentTime - m_lastFrameTime) / 1.0e9;
    m_lastFrameTime = currentTime;

    if (showingPrologue()) {
        m_introTime += qBound(0.0, deltaTime, .1);
        if (m_introTime >= 2.6) skipPrologue();
        requestGameFrame();
        return;
    }
    if (inLesson() || obstacleActive()) return; // Sensor-driven scenes suspend gameplay.
    // Ignore negative/non-finite intervals and cap stalls to avoid tunnelling.
    if (!std::isfinite(deltaTime) || deltaTime < 0.0)
        deltaTime = 0.0;
    if (deltaTime > 0.1) m_clampedSeconds += deltaTime - 0.1;
    deltaTime = qMin(deltaTime, 0.1);
    
    // Fixed-step simulation keeps collision and movement behaviour independent
    // of GUI timer jitter. The frame delta is capped above to bound catch-up work.
    constexpr double fixedStep = kFixedSimulationStepSeconds;
    m_simulationAccumulator += deltaTime;
    QElapsedTimer simulationTimer;
    simulationTimer.start();
    int steps = 0;
    const quint64 revision = m_simulationRevision;
    while (m_simulationAccumulator >= fixedStep && steps < 24 && m_isRunning && !m_isPaused && !obstacleActive()) {
        if (m_live.tick(fixedStep) && !m_live.timingGame())
            emit soundCue(420);
        m_sceneSeconds += fixedStep;
        if (m_sceneSeconds >= 96) m_sceneSeconds -= 96;
        update(fixedStep);
        // Synchronous callbacks may restart/reset the game or resume it.
        // The new timing state must not inherit work from this old pump.
        if (revision != m_simulationRevision) return;
        m_simulationAccumulator -= fixedStep;
        ++steps;
    }
    const qint64 simulationNs = simulationTimer.nsecsElapsed();
    ++m_timerPumpCount;
    m_simulationTotalNs += simulationNs;
    m_simulationMaxNs = qMax(m_simulationMaxNs, simulationNs);
    m_frameCount += static_cast<quint64>(steps);
    if (steps == 24 && m_simulationAccumulator >= fixedStep) {
        m_discardedCatchupSteps += static_cast<quint64>(m_simulationAccumulator / fixedStep);
        m_simulationAccumulator = std::fmod(m_simulationAccumulator, fixedStep);
    }

    // Preserve the full accumulator fraction. Each rendered frame blends the
    // previous and current fixed-step states, avoiding stepped motion when
    // presentation runs at 120 Hz and simulation at 240 Hz.
    m_renderInterpolationAlpha = qBound(0.0, m_simulationAccumulator / fixedStep, 1.0);
    requestGameFrame();
}

void GameEngine::sampleGraphicsTemperature()
{
    if (m_temperaturePath.isEmpty()) {
        const QDir thermal(QStringLiteral("/sys/class/thermal"));
        const auto zones = thermal.entryList(QStringList{QStringLiteral("thermal_zone*")},
                                             QDir::Dirs | QDir::NoDotAndDotDot);
        for (const auto& zone : zones) {
            const QString base = thermal.filePath(zone);
            QFile type(base + QStringLiteral("/type"));
            if (!type.open(QIODevice::ReadOnly)) continue;
            const auto name = type.read(64).trimmed();
            if (name == "cpu-thermal" || name == "cpu_thermal" || name == "cpu") {
                m_temperaturePath = base + QStringLiteral("/temp");
                break;
            }
        }
    }
    m_cpuMilliC = -1;
    if (!m_temperaturePath.isEmpty()) {
        QFile sensor(m_temperaturePath);
        if (sensor.open(QIODevice::ReadOnly)) {
            bool ok = false;
            const int value = sensor.read(64).trimmed().toInt(&ok);
            if (ok && value >= 0 && value <= 125000) m_cpuMilliC = value;
        } else {
            m_temperaturePath.clear();
        }
    }
    m_heatLevel = visual::qualityLevel(m_heatLevel, m_cpuMilliC, m_adaptiveGraphics);
    updateGraphicsLevel();
}

void GameEngine::updateGraphicsLevel()
{
    const int next = qMax(m_profileReduction, qMax(m_heatLevel, m_loadLevel));
    if (next != m_graphicsReduction) m_lastRequestSlot = -1;
    m_graphicsReduction = next;
}

void GameEngine::requestGameFrame()
{
    const int fps = visual::effectiveFps(m_requestFps, m_graphicsReduction);
    if (fps && m_isRunning && !m_isPaused && m_monotonicClock.isValid()
        && !frameDue(m_monotonicClock.nsecsElapsed(), fps, m_lastRequestSlot)) {
        ++m_suppressedRequests;
        return;
    }
    ++m_frameRequests;
    refreshScene();
}

void GameEngine::refreshScene()
{
    if (m_glSurface && m_isRunning) {
        m_glSurface->update();
        return;
    }
    QWidget::update();
}

void GameEngine::setSensorAdmission(bool enabled)
{
    std::lock_guard<std::mutex> lock(m_sensorMailboxMutex);
    m_burst.head = m_burst.count = 0;
    m_acceptSensorInput = enabled;
    m_sensorDispatchGeneration.fetch_add(1, std::memory_order_acq_rel);
    m_sensorDispatchQueued.store(false, std::memory_order_release);
    m_pendingSensorValue.store(0.0, std::memory_order_relaxed);
    m_pendingSensorValueAvailable.store(false, std::memory_order_relaxed);
    m_pendingInvalidInputCount.store(0, std::memory_order_relaxed);
}

void GameEngine::prepareObstacle(const QString& game, int stage)
{
    const Course* course = courseFor(canonicalGameId(game).toLatin1().constData());
    m_gate = {nullptr,0};
    m_live = {};
    if (course && stage >= 0 && isRunning())
        m_live = {course, std::min(stage, 2)};
    if (course && stage >= 0 && stage < 3 && isRunning()) m_gate = {course,stage};
    refreshScene();
}

void GameEngine::showPrologue(const QString& game, int stage)
{
    if (!isRunning() || isPaused() || inLesson()) return;
    m_intro = storyFor(game);
    m_introStage = qBound(0,stage,3);
    m_introTime = 0;
    refreshScene();
}

void GameEngine::startLesson(const QString& id)
{
    if (!isRunning() || isPaused()) return;
    m_lesson = {};
    skipPrologue();
    m_lesson.mission = missionFor(id);
    refreshScene();
}

void GameEngine::skipLesson()
{
    if (!inLesson() || !isRunning() || isPaused()) return;
    m_lesson = {};
    m_lastFrameTime = m_monotonicClock.nsecsElapsed();
    refreshScene();
    emit lessonEnded();
}

void GameEngine::handleTimedInput(double value, quint64 arrivalNs)
{
    if (!arrivalNs || QThread::currentThread() != thread() || !isRunning() || isPaused()) return;
    if (showingPrologue()) return;
    if (inLesson()) {
        if (m_lesson.feed(value, arrivalNs)) {
            if (m_lesson.step == 3) {
                skipLesson();
                return;
            }
            emit soundCue(730);
        }
        requestGameFrame();
        return;
    }
    if (obstacleActive()) {
        const int before = m_gate.passed;
        if (m_gate.feed(value,arrivalNs)) {
            m_simulationAccumulator = 0;
            m_lastFrameTime = m_monotonicClock.nsecsElapsed();
            emit soundCue(890);
        } else if (before != m_gate.passed) {
            emit soundCue(before < m_gate.passed ? 660 : 240);
        }
        requestGameFrame();
        return;
    }
    QPointer<GameEngine> guard(this);
    const auto previous = m_arrivalNs;
    m_arrivalNs = arrivalNs;
    handleSensorInput(value);
    if (guard) m_arrivalNs = previous;
}

void GameEngine::handleSensorInput(double value)
{
    if (QThread::currentThread() == thread()) {
        if (!m_isRunning || m_isPaused) return;
        if (std::isfinite(value)) {
            // A direct valid sample supersedes older worker samples already
            // admitted to the mailbox, not future samples or invalid counters.
            std::lock_guard<std::mutex> lock(m_sensorMailboxMutex);
            m_burst.head = m_burst.count = 0;
            m_pendingSensorValueAvailable.store(false, std::memory_order_relaxed);
        }
        deliverSensorInput(value);
        return;
    }

    // Worker threads never access GUI-owned state. Admission, pending value
    // and generation are serialized with pause/stop/reset/start.
    std::lock_guard<std::mutex> lock(m_sensorMailboxMutex);
    if (!m_acceptSensorInput) return;
    if (std::isfinite(value)) {
        if (m_bufferEdges) m_burst.push(value);
        m_pendingSensorValue.store(value, std::memory_order_relaxed);
        m_pendingSensorValueAvailable.store(true, std::memory_order_relaxed);
    } else {
        m_pendingInvalidInputCount.fetch_add(1, std::memory_order_relaxed);
    }
    const quint64 generation = m_sensorDispatchGeneration.load(std::memory_order_relaxed);
    if (m_sensorDispatchQueued.exchange(true, std::memory_order_relaxed)) return;
    QPointer<GameEngine> guard(this);
    const bool queued = QMetaObject::invokeMethod(this, [guard, generation] {
        if (!guard) return;
        bool available = false;
        double pending = 0.0;
        Burst batch;
        {
            std::lock_guard<std::mutex> lock(guard->m_sensorMailboxMutex);
            if (!guard->m_acceptSensorInput ||
                guard->m_sensorDispatchGeneration.load(std::memory_order_relaxed) != generation)
                return;
            guard->m_sensorDispatchQueued.store(false, std::memory_order_relaxed);
            guard->m_invalidInputCount += guard->m_pendingInvalidInputCount.exchange(
                0, std::memory_order_relaxed);
            available = guard->m_pendingSensorValueAvailable.exchange(false, std::memory_order_relaxed);
            if (guard->m_bufferEdges) {
                batch = guard->m_burst;
                guard->m_burst.head = guard->m_burst.count = 0;
                available = false;
            }
            pending = guard->m_pendingSensorValue.load(std::memory_order_relaxed);
        }
        // Never hold the mailbox mutex while running derived game code.
        for (unsigned i = 0; i < batch.count; ++i) {
            if (!guard || guard->m_sensorDispatchGeneration.load() != generation) return;
            const auto& sample = batch.data[(batch.head + i) % batch.data.size()];
            if (std::chrono::steady_clock::now() - sample.at <= std::chrono::milliseconds(100))
                guard->deliverSensorInput(sample.value);
        }
        if (available) guard->deliverSensorInput(pending);
    }, Qt::QueuedConnection);
    if (!queued) m_sensorDispatchQueued.store(false, std::memory_order_relaxed);
}

void GameEngine::deliverSensorInput(double value)
{
    if (!m_isRunning || m_isPaused) return;
    if (!std::isfinite(value)) {
        ++m_invalidInputCount;
        return;
    }
    m_sensorValue = value;
    // Count only values delivered to the derived game, not coalesced or
    // inactive-session samples. Nonfinite input remains a separate metric.
    if (!handleInput(value) && m_rejectedInputCount < std::numeric_limits<quint64>::max())
        ++m_rejectedInputCount;
    requestGameFrame();
}

void GameEngine::setScore(int score)
{
    if (m_score != score) {
        if (score > m_score && m_isRunning && !m_isPaused &&
            (!m_rewardTime.isValid() || m_rewardTime.elapsed() >= 500)) {
            m_rewardTime.start();
            m_medalReward = false;
        }
        m_score = score;
        emit scoreChanged(m_score);
    }
}

void GameEngine::addScore(int points)
{
    if (points == 0)
        return;
    const qint64 total = static_cast<qint64>(m_score) + points;
    setScore(static_cast<int>(qBound<qint64>(
        std::numeric_limits<int>::min(), total, std::numeric_limits<int>::max())));
}

void GameEngine::renderInterpolated(QPainter& painter, double alpha)
{
    Q_UNUSED(alpha);
    render(painter);
}

void GameEngine::drawBackdrop(QPainter& painter, const QString& id,
                              const std::function<void(QPainter&)>& paint)
{
    static const bool enabled = qgetenv("BIOFEEDBACK_CACHE_BACKDROPS") == "1";
    const qint64 pixels = qint64(width()) * height();
    if (enabled && isRunning() && devicePixelRatioF() == 1.0 && pixels > 0 &&
        pixels <= 1920 * 1080 && pixels * 4 <= qint64(QPixmapCache::cacheLimit()) * 1024 &&
        painter.paintEngine() && painter.paintEngine()->type() == QPaintEngine::OpenGL2 &&
        painter.worldTransform().isIdentity()) {
        const auto key = QStringLiteral("biofeedback.scene.v1.%1.%2.%3.%4")
            .arg(id).arg(width()).arg(height()).arg(graphicsReduction());
        QPixmap layer;
        if (QPixmapCache::find(key, &layer)) {
            ++m_backdropHits;
            painter.drawPixmap(0, 0, layer);
            return;
        }
        layer = QPixmap(size());
        if (!layer.isNull()) {
            QPainter build(&layer);
            if (build.isActive()) {
                build.setRenderHint(QPainter::Antialiasing, painter.testRenderHint(QPainter::Antialiasing));
                paint(build);
                build.end();
                QPixmapCache::insert(key, layer);
                painter.drawPixmap(0, 0, layer);
                return;
            }
        }
    }
    painter.save();
    paint(painter);
    painter.restore();
}

void GameEngine::drawHud(QPainter& painter, int x, int y, const QString& text, bool secondary)
{
    drawHud(painter, QRectF(x, y, 0, 0), -1, text, secondary);
}

void GameEngine::drawHud(QPainter& painter, const QRectF& box, int flags, const QString& text, bool secondary)
{
    const auto draw = [&](QPainter& target) {
        if (flags == -1) target.drawText(box.topLeft(), text);
        else target.drawText(box, flags, text);
    };
    if (!m_cacheHud || m_paintEngine != QStringLiteral("opengl") ||
        devicePixelRatioF() != 1.0 || !painter.worldTransform().isIdentity() ||
        painter.pen().brush().style() != Qt::SolidPattern ||
        painter.backgroundMode() != Qt::TransparentMode || text.isEmpty()) {
        draw(painter);
        return;
    }
    auto& label = m_labels[secondary ? 1 : 0];
    const auto color = painter.pen().color();
    const int hints = int(painter.renderHints());
    const bool match = label.cachedText == text && label.cachedFont == painter.font() &&
        label.cachedColor == color && label.cachedBox == box && label.cachedFlags == flags &&
        label.cachedHints == hints && label.cachedDirection == painter.layoutDirection();
    if (!match) {
        // Wait for a repeat before paying for an upload. Independent slots for the title and status.
        label.cachedTexture = QPixmap();
        label.cachedText = text;
        label.cachedFont = painter.font();
        label.cachedColor = color;
        label.cachedBox = box;
        label.cachedFlags = flags;
        label.cachedHints = hints;
        label.cachedDirection = painter.layoutDirection();
        draw(painter);
        return;
    }
    if (!label.cachedTexture.isNull()) {
        ++m_labelHits;
        painter.drawPixmap(label.cachedBounds.topLeft(), label.cachedTexture);
        return;
    }
    const QRect bounds = (flags == -1
        ? QFontMetricsF(painter.font(), painter.device()).boundingRect(text).translated(box.topLeft())
        : box).toAlignedRect().adjusted(-3, -3, 3, 3);
    if (bounds.isEmpty() || bounds.width() > 4096 || bounds.height() > 160 ||
        bounds.width() * bounds.height() > 262144) {
        draw(painter);
        return;
    }
    label.cachedBounds = bounds;
    {
        label.cachedTexture = QPixmap(bounds.size());
        if (label.cachedTexture.isNull()) { draw(painter); return; }
        label.cachedTexture.fill(Qt::transparent);
        QPainter target(&label.cachedTexture);
        if (!target.isActive()) { label.cachedTexture = QPixmap(); draw(painter); return; }
        target.setFont(painter.font());
        target.setPen(painter.pen());
        target.setLayoutDirection(painter.layoutDirection());
        target.setRenderHint(QPainter::TextAntialiasing, painter.testRenderHint(QPainter::TextAntialiasing));
        target.translate(-bounds.topLeft());
        draw(target);
    }
    painter.drawPixmap(bounds.topLeft(), label.cachedTexture);
}

void GameEngine::drawAtmosphere(QPainter& p, Atmosphere style, QRectF field, QPointF focus)
{
    if (graphicsReduction() >= 2 || width()<32 || height()<32) return;
    if (field.isEmpty()) field = rect();
    focus.setX(qBound(0.0,focus.x(),1.0));
    focus.setY(qBound(0.0,focus.y(),1.0));
    // Keep the focus in scene coordinates, including inset lakes.
    m_lightFocus = QPointF((field.x()+focus.x()*field.width())/width(),
                           (field.y()+focus.y()*field.height())/height());
    if (style == Atmosphere::Quiet) field.setHeight(field.height()*0.10);
    p.save();
    p.setPen(Qt::NoPen);
    if (style == Atmosphere::Hills) {
        // Two tiled ridgelines travel at different speeds, wrapping at 96 s.
        for (int plane=1; plane<=2; ++plane) {
            p.setBrush(plane==1 ? QColor(85,123,155,72) : QColor(23,67,86,90));
            const double step = field.width()/6;
            const double travel = m_sceneSeconds*plane/96.0 + (focus.x()-.5)*.045*plane;
            const double shift = (travel-std::floor(travel))*field.width();
            QPointF ridge[16];
            ridge[0] = QPointF(field.left()-shift,field.bottom());
            for (int i=0;i<13;++i) {
                const double peak = ((i*5+plane)%6)*0.032;
                ridge[i+1] = QPointF(field.left()+i*step-shift,
                    field.top()+field.height()*(0.35+0.13*plane+peak));
            }
            ridge[14] = QPointF(field.right()+field.width()-shift,field.bottom());
            ridge[15] = ridge[0];
            p.drawPolygon(ridge,16);
            if (!graphicsReduction()) {
                // Pick the sun-facing slopes using the same light cycle as the GPU.
                const double sunX = -0.44+0.38*std::sin(m_sceneSeconds*0.5235987756);
                p.setPen(QPen(QColor(255,230,174,qRound(24-46*sunX)),plane));
                for (int i=1;i<13;++i)
                    if (ridge[i+1].y()<ridge[i].y()) p.drawLine(ridge[i],ridge[i+1]);
                p.setPen(Qt::NoPen);
            }
        }
    }
    const bool sea = style == Atmosphere::Sea;
    const QColor tint = style == Atmosphere::Stars ? QColor(194,226,255,225)
                      : style == Atmosphere::Quiet ? QColor(140,210,255,65)
                      : sea ? QColor(173,254,255,180) : QColor(255,230,161,150);
    bool drawn = false;
#ifndef QT_NO_OPENGL
    const bool balanced = m_profileReduction == 1 && !m_heatLevel && !m_loadLevel;
    if ((!graphicsReduction() || balanced) && m_glSurface && p.device() == m_glSurface) {
        auto& gpu = static_cast<GlSurface*>(m_glSurface)->effects;
        const int environment = sea ? 1 : style == Atmosphere::Stars ? 2 :
                                style == Atmosphere::Hills ? 3 : style == Atmosphere::Quiet ? 4 : 0;
        if (gpu) drawn = gpu->draw(p,size(),false,m_sceneSeconds,1,tint,nullptr,&field,
                                   sea,m_sceneSeconds,focus,environment,balanced);
    }
#endif
    if (!drawn && sea) {
        p.setPen(QPen(QColor(132,245,255,91),1.5));
        QPointF wave[49];
        for (int i=0;i<=48;++i)
        {
            const double x = i/48.0;
            const double d = std::abs(x-focus.x());
            const double wake = qMax(0.0,1.0-5*d)*std::sin(46*d-m_sceneSeconds*6.2831853);
            wave[i] = QPointF(field.left()+field.width()*x,
                              field.top()+6+3*std::sin(i*.65+m_sceneSeconds*3.14159265)+2*wake);
        }
        p.drawPolyline(wave,49);
        if (field.height()>24) {
            p.setPen(QPen(QColor(106,202,234,64),1));
            for (int i=0;i<=48;++i)
                wave[i].ry() += 9+2*std::sin(i*.33-m_sceneSeconds*1.570796327);
            p.drawPolyline(wave,49);
        }
    }
    p.restore();
}

bool GameEngine::drawGpuObject(QPainter& painter, QPointF center, double radius,
                               QColor tint, bool crystal, double rotation)
{
#ifndef QT_NO_OPENGL
    if (!graphicsReduction() && m_glSurface && painter.device() == m_glSurface &&
        !painter.hasClipping() && painter.opacity() == 1.0) {
        auto& gpu = static_cast<GlSurface*>(m_glSurface)->effects;
        if (gpu) {
            const auto mapped = painter.combinedTransform().map(center);
            return gpu->draw(painter,size(),crystal,rotation/270.0,radius,tint,&mapped,nullptr,false,m_sceneSeconds,m_lightFocus);
        }
    }
#else
    Q_UNUSED(painter); Q_UNUSED(center); Q_UNUSED(radius); Q_UNUSED(tint);
    Q_UNUSED(crystal); Q_UNUSED(rotation);
#endif
    return false;
}

void GameEngine::renderMeasured(QPainter& painter, double alpha)
{
    if (auto* engine = painter.paintEngine()) {
        const auto type = engine->type();
        m_paintEngine = type == QPaintEngine::Raster ? QStringLiteral("raster")
            : (type == QPaintEngine::OpenGL2 || type == QPaintEngine::OpenGL)
                ? QStringLiteral("opengl") : QStringLiteral("other");
    }
    QElapsedTimer renderTimer;
    renderTimer.start();
    m_lightFocus = QPointF(.5,.5);
    if (showingPrologue()) {
        painter.save();
        painter.setRenderHint(QPainter::Antialiasing, graphicsReduction() < 2);
        panorama(painter,rect(),*m_intro,m_introStage,m_introTime,graphicsReduction());
        painter.fillRect(QRectF(0,height()*.68,width(),height()*.32), QColor(4,13,31,210));
        painter.setPen(Qt::white);
        painter.setFont(QFont(QStringLiteral("Sans Serif"),qBound(11,width()/48,26),QFont::Bold));
        painter.drawText(QRectF(width()*.04,height()*.69,width()*.92,height()*.26),
                         Qt::AlignCenter | Qt::TextWordWrap,QString::fromUtf8(m_intro->scenes[m_introStage]));
        painter.fillRect(QRectF(0,height()-5,width()*m_introTime/2.6,5),QColor(83,235,205));
        painter.restore();
    } else if (inLesson()) {
        paintLesson(painter, rect(), m_lesson, graphicsReduction());
    } else if (obstacleActive()) {
        paintObstacle(painter,rect(),m_gate,graphicsReduction());
    } else {
        painter.save();
        renderInterpolated(painter, alpha);
        painter.restore();
        const auto gpuEffect = [&](bool gem, float time, float extent, QColor tint) {
#ifndef QT_NO_OPENGL
            if (graphicsReduction() == 0 && m_glSurface && painter.device() == m_glSurface) {
                auto& gpu = static_cast<GlSurface*>(m_glSurface)->effects;
                if (gpu) return gpu->draw(painter,size(),gem,time,extent,tint,nullptr,nullptr,false,m_sceneSeconds,m_lightFocus);
            }
#else
            Q_UNUSED(gem); Q_UNUSED(time); Q_UNUSED(extent); Q_UNUSED(tint);
#endif
            return false;
        };
        if (m_live.visible()) {
            painter.save();
            const bool warning = m_live.time < 4.0;
            const QColor accent = warning ? QColor(255,209,94) : QColor(86,228,255);
            const QRectF strip(0, height()-23, width(), 23);
            const double fraction = warning ? (m_live.time-3.0) : (7.0-m_live.time)/3.0;
            painter.fillRect(strip, QColor(7,16,36,195));
            painter.fillRect(QRectF(strip.left(),strip.bottom()-2,width()*fraction,2), accent);
            if (graphicsReduction() < 2) {
                const QPointF point(width()*fraction,strip.bottom());
                if (!graphicsReduction()) art::glow(painter,point,28,accent);
                painter.setBrush(accent);
                painter.setPen(Qt::NoPen);
                painter.drawEllipse(point,3,3);
                const double span = height() * 0.24 * (warning ? fraction : surge());
                if (!gpuEffect(false, m_live.time, 2*span/qMax(1,height()), accent)) {
                    for (int side : {0, width()-4})
                        painter.fillRect(QRectF(side,height()*0.5-span,4,2*span),accent);
                }
            }
            // Preview the same envelope as the simulation, without advancing it.
            const bool preview = width() >= 440 && graphicsReduction() < 2;
            if (preview) {
                QPointF curve[25];
                for (int i = 0; i <= 24; ++i) {
                    curve[i] = QPointF(12 + i * 3, strip.bottom()-5-13*m_live.previewPower(i/24.0));
                }
                painter.setPen(QPen(accent,1.5));
                painter.drawPolyline(curve,25);
                if (!warning) {
                    const double x = 12 + 72 * (1-fraction);
                    painter.setPen(QPen(Qt::white,2));
                    painter.drawLine(QPointF(x,strip.top()+2),QPointF(x,strip.bottom()-4));
                }
            }
            painter.setPen(accent);
            auto font = painter.font();
            font.setPixelSize(13);
            painter.setFont(font);
            const int ticks = m_live.tenthsLeft();
            const QString timer = QStringLiteral("%1,%2 s").arg(ticks/10).arg(ticks%10);
            const QRectF label = strip.adjusted(preview ? 94 : 4,0,-4,0);
            const QString message = (warning ? QStringLiteral("Za ") : QStringLiteral("Jeszcze "))
                + timer + QStringLiteral("  •  ") + QString::fromUtf8(m_live.course->warning);
            painter.drawText(label,Qt::AlignCenter,painter.fontMetrics().elidedText(
                message,Qt::ElideRight,qMax(0,int(label.width()))));
            painter.restore();
        }
        if (m_rewardTime.isValid()) {
            const double t = m_rewardTime.elapsed()/480.0;
            if (t < 1) {
                QColor tint = m_medalReward ? QColor(255,209,94) : QColor(89,239,206);
                tint.setAlphaF(1-t);
                const double radius = qMin(18.0,width()*0.045)*(0.6+0.4*std::sin(3.14159265*t));
                const bool drawn = gpuEffect(true,t,radius,tint);
                if (!drawn && !graphicsReduction()) {
                    painter.save();
                    painter.setPen(Qt::NoPen);
                    painter.setBrush(QColor(4,10,24,qRound(105*(1-t))));
                    const double dx = radius*(0.44-0.38*std::sin(m_sceneSeconds*0.52359878));
                    for (double side : {0.055,0.945})
                        painter.drawEllipse(QPointF(width()*side+dx,height()*.48+radius*.8),
                                            radius*(1.0+0.12*std::cos(t*9.42478)),radius*.32);
                    painter.restore();
                }
                paintReward(painter, rect(), t, graphicsReduction(), m_medalReward, drawn);
            }
        }
    }
    const qint64 renderNs = renderTimer.nsecsElapsed();
    if (m_adaptiveGraphics && m_isRunning && !m_isPaused) {
        m_windowNs += renderNs;
        if (++m_windowFrames == 60) {
            m_loadLevel = visual::drawLevel(m_loadLevel, m_windowNs / m_windowFrames);
            m_windowNs = m_windowFrames = 0;
            updateGraphicsLevel();
        }
    }
    ++m_renderFrameCount;
    m_renderTotalNs += renderNs;
    m_renderMaxNs = qMax(m_renderMaxNs, renderNs);
}

void GameEngine::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event);
    if (glSceneVisible()) return;
    
    // Tworzenie obiektu malującego
    QPainter painter(this);
    
    // Pixel-art rendering is the low-cost default. Individual games may
    // explicitly enable smoothing only where it materially improves clarity.
    painter.setRenderHint(QPainter::Antialiasing, false);
    painter.setRenderHint(QPainter::TextAntialiasing, false);

    // Running games render an opaque background themselves. Avoid a second
    // full-window fill on every presentation frame.
    if (m_isRunning) {
        renderMeasured(painter, renderInterpolationAlpha());
    } else {
        painter.fillRect(rect(), Qt::black);
        // Ekran startowy/końcowy
        painter.setPen(Qt::white);
        painter.setFont(QFont("Arial", 12, QFont::Bold));
        painter.drawText(rect(), Qt::AlignCenter, 
                        m_finished ? tr("%1\nWynik: %2").arg(endHeading()).arg(m_score)
                                    : "Naciśnij Start aby rozpocząć");
    }
}

void GameEngine::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    if (m_glSurface) m_glSurface->setGeometry(rect());
    
    // Odświeżenie widoku po zmianie rozmiaru
    if (m_isRunning) {
        QWidget::update();
    }
}

} // namespace games
