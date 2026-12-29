#include "games/GameEngine.hpp"
#if __has_include("games/GameSignalWatchdog.hpp")
#include "games/GameSignalWatchdog.hpp"
#define HAS_SIGNAL_WATCHDOG 1
#endif
#include <QApplication>
#include <QTemporaryFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QDateTime>
#include <QSysInfo>
#include <QVariant>
#include <QEventLoop>
#include <QImage>
#include <QTimer>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <limits>
#include <thread>
#include <atomic>
#include <future>
#include <chrono>
#include <QCoreApplication>
#include <QEvent>

#define REQUIRE(condition) do { \
    if (!(condition)) { \
        std::fprintf(stderr, "GameEngine regression failed at %s:%d: %s\n", __FILE__, __LINE__, #condition); \
        std::abort(); \
    } \
} while (false)

class TestGame final : public games::GameEngine {
public:
    using GameEngine::GameEngine;
    using GameEngine::frameDue;
    void enableGlPilot() { enableGlPresentation(); }
    void enableEdges() { m_bufferEdges = true; }
    QString gameName() const override { return QStringLiteral("TestGame"); }
    double lastInput() const { return m_sensorValue; }
    double lastDelta() const { return m_lastDelta; }
    int inputCount() const { return m_inputCount; }
    int initializeCount() const { return m_initializeCount; }
    void award(int points) { addScore(points); }
    void restartOnUpdate() { m_restartOnUpdate = true; }
    double accumulator() const { return m_simulationAccumulator; }
    double interpolation() const { return renderInterpolationAlpha(); }
    void seedInterpolation() {
        m_simulationAccumulator = kFixedSimulationStepSeconds * 0.5;
        m_renderInterpolationAlpha = 0.5;
    }
protected:
    void initialize() override { m_lastDelta = 0.0; ++m_initializeCount; }
    void update(double deltaTime) override {
        m_lastDelta = deltaTime;
        if (m_restartOnUpdate) {
            m_restartOnUpdate = false;
            stop();
            start();
        }
    }
    void render(QPainter& painter) override {
        drawHud(painter, QRectF(8, 8, 180, 32), Qt::AlignCenter, QStringLiteral("HUD probe"));
    }
    bool handleInput(double value) override { ++m_inputCount; return value != -123.0; }
private:
    double m_lastDelta = 0.0;
    int m_inputCount = 0;
    int m_initializeCount = 0;
    bool m_restartOnUpdate = false;
};

static void waitForEvents(int milliseconds)
{
    QEventLoop loop;
    QTimer::singleShot(milliseconds, &loop, &QEventLoop::quit);
    loop.exec();
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    // Run directly on a display with BIOFEEDBACK_TEST_GL=1 (not offscreen CTest).
    if (qgetenv("BIOFEEDBACK_TEST_GL") == "1") {
        qputenv("BIOFEEDBACK_GAME_GL", "1");
        qputenv("BIOFEEDBACK_CACHE_HUD", "1");
        TestGame gpu;
        gpu.enableGlPilot();
        REQUIRE(gpu.getGameStats().contains(QStringLiteral("gl_state=requested")));
        gpu.resize(640, 480);
        gpu.show();
        gpu.start();
        waitForEvents(1500);
        const auto stats = gpu.getGameStats();
        std::fprintf(stderr, "%s\n", qPrintable(stats));
        REQUIRE(stats.contains(QStringLiteral("gl_state=active")));
        REQUIRE(stats.contains(QStringLiteral("paint_engine=opengl")));
        REQUIRE(!stats.contains(QStringLiteral("gl_renderer=unknown")));
        REQUIRE(stats.contains(QStringLiteral("gl_swaps=")));
        REQUIRE(!stats.contains(QStringLiteral("gl_swaps=0;")));
        if (gpu.devicePixelRatioF() == 1.0) {
            REQUIRE(stats.contains(QStringLiteral("hud_hits=")));
            REQUIRE(!stats.contains(QStringLiteral("hud_hits=0;")));
        }
        gpu.pause();
        gpu.resize(800, 450);
        waitForEvents(100);
        REQUIRE(gpu.getGameStats().contains(QStringLiteral("gl_state=active")));
        gpu.resume();
        gpu.stop();
        REQUIRE(gpu.getGameStats().contains(QStringLiteral("gl_state=ready")));
        gpu.start();
        waitForEvents(1200);
        REQUIRE(gpu.getGameStats().contains(QStringLiteral("gl_state=active")));
        gpu.stop();
        return 0;
    }
    if (QGuiApplication::platformName() == QStringLiteral("offscreen")) {
        const auto oldMode = qgetenv("BIOFEEDBACK_GAME_GL");
        qputenv("BIOFEEDBACK_GAME_GL", "1");
        TestGame fallback;
        fallback.enableGlPilot();
        fallback.start();
        QImage frame(fallback.size(), QImage::Format_ARGB32_Premultiplied);
        fallback.QWidget::render(&frame);
        REQUIRE(fallback.getGameStats().contains(QStringLiteral("paint_engine=raster")));
        REQUIRE(fallback.getGameStats().contains(QStringLiteral("gl_state=fallback")));
        REQUIRE(fallback.getGameStats().contains(QStringLiteral("gl_swaps=0;")));
        fallback.stop();
        const auto oldProfile = qgetenv("BIOFEEDBACK_GL_PROFILE");
        qputenv("BIOFEEDBACK_GAME_GL", "auto");
        const auto checkProfile = [](int ageDays, int width, bool accepted) {
            TestGame scene;
            scene.resize(960, 540);
            scene.setProperty("biofeedbackGameId", QVariant(QStringLiteral("sin")));
            QTemporaryFile file;
            REQUIRE(file.open());
            const QJsonObject entry{{"backend", "gl"}, {"renderer", "V3D 4.2"},
                {"platform", QGuiApplication::platformName()}, {"qt", QString::fromLatin1(qVersion())},
                {"width", width}, {"height", 540}, {"dpr", scene.devicePixelRatioF()}};
            const QJsonObject profile{{"schema", 1}, {"host", QSysInfo::machineHostName()},
                {"created", double(QDateTime::currentSecsSinceEpoch() - ageDays * 86400)},
                {"games", QJsonObject{{"sin", entry}}}};
            const auto payload = QJsonDocument(QJsonObject{{"profile", profile}}).toJson();
            REQUIRE(file.write(payload) == payload.size());
            file.close();
            qputenv("BIOFEEDBACK_GL_PROFILE", file.fileName().toLocal8Bit());
            scene.enableGlPilot();
            scene.start();
            // The offscreen platform rejects the context only after profile acceptance.
            REQUIRE(scene.getGameStats().contains(accepted ? QStringLiteral("gl_state=fallback;")
                                                           : QStringLiteral("gl_state=raster;")));
            scene.stop();
        };
        checkProfile(0, 960, true);
        checkProfile(8, 960, false);
        checkProfile(0, 1280, false);
        if (oldProfile.isNull()) qunsetenv("BIOFEEDBACK_GL_PROFILE");
        else qputenv("BIOFEEDBACK_GL_PROFILE", oldProfile);
        if (oldMode.isNull()) qunsetenv("BIOFEEDBACK_GAME_GL");
        else qputenv("BIOFEEDBACK_GAME_GL", oldMode);
    }
#ifdef HAS_SIGNAL_WATCHDOG
    // BF-082: deterministic boundaries, no wall-clock sleeps.
    using Decision = games::GameSignalWatchdog::Decision;
    games::GameSignalWatchdog watchdog;
    constexpr std::uint64_t start = 1000000000ULL;
    REQUIRE(watchdog.accept(start, start, true) == Decision::Ignore);
    watchdog.begin(start);
    REQUIRE(!watchdog.expired(start));
    REQUIRE(watchdog.remainingMs(start) == 250);
    REQUIRE(watchdog.accept(start - 1, start + 1, true) == Decision::Ignore);
    REQUIRE(watchdog.accept(start + 100000000, start + 110000000, true) == Decision::Accept);
    REQUIRE(watchdog.accept(start + 90000000, start + 120000000, false) == Decision::Ignore);
    REQUIRE(!watchdog.expired(start + 349999999));
    REQUIRE(watchdog.remainingMs(start + 349999999) == 1);
    REQUIRE(watchdog.expired(start + 350000000));
    // A new sample cannot silently reopen an already expired game.
    REQUIRE(watchdog.accept(start + 350000001, start + 350000001, true) == Decision::Pause);
    watchdog.begin(start);
    REQUIRE(watchdog.accept(start + 100, start + 50, true) == Decision::Pause);
    watchdog.begin(start);
    REQUIRE(watchdog.accept(start + 100, start + 101, false) == Decision::Pause);
    watchdog.clear();
    REQUIRE(!watchdog.expired(start + 999999999));
    watchdog.begin(start);
    REQUIRE(watchdog.expired(start + 250000000));
#else
    std::fprintf(stderr, "BF-082: deterministic standalone signal watchdog unavailable\n");
    return 1;
#endif

    // No wall-clock timing is required to exercise the accumulator reset.
    TestGame statsResetGame;
    statsResetGame.start();
    statsResetGame.seedInterpolation();
    REQUIRE(statsResetGame.accumulator() > 0.0 && statsResetGame.interpolation() == 0.5);
    statsResetGame.resetGameStats();
    REQUIRE(statsResetGame.isRunning() && !statsResetGame.isPaused());
    REQUIRE(statsResetGame.accumulator() == 0.0 && statsResetGame.interpolation() == 0.0);
    statsResetGame.stop();

    TestGame game;
    game.resize(320, 240);

    game.start();
    REQUIRE(game.isRunning() && !game.isPaused());
    REQUIRE(game.initializeCount() == 1);
    waitForEvents(70);
    REQUIRE(game.getGameStats().contains(QStringLiteral("state=running")));
    game.award(5);
    game.start();
    REQUIRE(game.getScore() == 5); // Repeated start preserves the active game.

    game.pause();
    REQUIRE(game.isPaused());
    REQUIRE(game.getGameStats().contains(QStringLiteral("state=paused")));
    game.start(); // start() while paused resumes instead of resetting.
    REQUIRE(game.isRunning() && !game.isPaused());
    REQUIRE(game.initializeCount() == 1);

    game.pause();
    game.resume();
    REQUIRE(game.isRunning() && !game.isPaused());
    waitForEvents(40);
    REQUIRE(game.lastDelta() > 0.0 && game.lastDelta() <= 1.0 / 240.0 + 1e-9);

    // A paused session must not continue advancing the fixed-step simulation.
    game.pause();
    const double pausedDelta = game.lastDelta();
    waitForEvents(40);
    REQUIRE(std::abs(game.lastDelta() - pausedDelta) < 1e-12);
    REQUIRE(game.isPaused());
    // BF-083: direct and queued samples must not mutate paused games.
    const int pausedInputs = game.inputCount();
    const double pausedValue = game.lastInput();
    game.handleSensorInput(17.0);
    std::thread pausedWorker([&game]() { game.handleSensorInput(18.0); });
    pausedWorker.join();
    waitForEvents(10);
    REQUIRE(game.inputCount() == pausedInputs);
    REQUIRE(game.lastInput() == pausedValue);
    game.resume();

    // Input admitted before pause must not cross the pause/resume boundary.
    const int beforePauseBoundary = game.inputCount();
    std::thread boundaryWorker([&game]() { game.handleSensorInput(19.0); });
    boundaryWorker.join();
    game.pause();
    game.resume();
    waitForEvents(10);
    REQUIRE(game.inputCount() == beforePauseBoundary);

    const int inputsBeforeBurst = game.inputCount();
    std::thread worker([&game]() {
        game.handleSensorInput(std::numeric_limits<double>::quiet_NaN());
        for (int sample = 0; sample < 1000; ++sample)
            game.handleSensorInput(static_cast<double>(sample));
    });
    worker.join();
    waitForEvents(10);
    REQUIRE(std::abs(game.lastInput() - 999.0) < 1e-9);
    // A burst produced before the GUI loop drains must be coalesced rather
    // than creating one queued Qt event per sensor sample.
    REQUIRE(game.inputCount() == inputsBeforeBurst + 1);
    REQUIRE(game.getGameStats().contains(QStringLiteral("invalid_inputs=1")));

    // A stopped/restarted engine must not apply an already queued old sample.
    std::thread staleWorker([&game]() { game.handleSensorInput(12345.0); });
    staleWorker.join();
    game.stop();
    game.start();
    const int inputsAfterRestart = game.inputCount();
    waitForEvents(20);
    REQUIRE(game.inputCount() == inputsAfterRestart);
    REQUIRE(std::abs(game.lastInput()) < 1e-9);

    // Public reset() must also discard a queued worker sample and its
    // availability flag before a subsequent start.
    std::thread resetWorker([&game]() { game.handleSensorInput(23456.0); });
    resetWorker.join();
    game.reset();
    REQUIRE(!game.isRunning() && !game.isPaused());
    REQUIRE(game.initializeCount() == 3); // Explicit reset rebuilds derived state once.
    game.start();
    REQUIRE(game.initializeCount() == 4); // Starting after reset initializes a fresh session once.
    const int inputsAfterReset = game.inputCount();
    waitForEvents(20);
    REQUIRE(game.inputCount() == inputsAfterReset);
    REQUIRE(std::abs(game.lastInput()) < 1e-9);

    // Invalid worker samples are counted on the GUI thread and must not
    // overwrite the most recent valid sample in the coalescing mailbox.
    std::thread invalidWorker([&game]() {
        game.handleSensorInput(42.5);
        game.handleSensorInput(std::numeric_limits<double>::infinity());
    });
    invalidWorker.join();
    waitForEvents(10);
    REQUIRE(std::abs(game.lastInput() - 42.5) < 1e-9);
    REQUIRE(game.getGameStats().contains(QStringLiteral("invalid_inputs=1")));

    const int inputsBeforeInvalid = game.inputCount();
    game.handleSensorInput(std::numeric_limits<double>::quiet_NaN());
    REQUIRE(game.inputCount() == inputsBeforeInvalid);
    REQUIRE(game.getGameStats().contains(QStringLiteral("invalid_inputs=2")));

    // BF-086: a finite sample declined by the derived game is distinct
    // from a nonfinite value rejected at the base-class boundary.
    game.handleSensorInput(-123.0);
    REQUIRE(game.getGameStats().contains(QStringLiteral("rejected_inputs=1")));
    REQUIRE(game.getGameStats().contains(QStringLiteral("invalid_inputs=2")));
    std::thread rejectedWorker([&game]() { game.handleSensorInput(-123.0); });
    rejectedWorker.join();
    waitForEvents(10);
    REQUIRE(game.getGameStats().contains(QStringLiteral("rejected_inputs=2")));
    game.handleSensorInput(5.0);
    REQUIRE(game.getGameStats().contains(QStringLiteral("rejected_inputs=2")));
    // Rejected inputs are counted only when actually delivered to an active game.
    game.pause();
    game.handleSensorInput(-123.0);
    std::thread pausedRejection([&game]() { game.handleSensorInput(-123.0); });
    pausedRejection.join();
    waitForEvents(10);
    REQUIRE(game.getGameStats().contains(QStringLiteral("rejected_inputs=2")));
    game.resume();

    game.award(std::numeric_limits<int>::max());
    game.award(1);
    REQUIRE(game.getScore() == std::numeric_limits<int>::max());

    game.stop();
    REQUIRE(!game.isRunning() && !game.isPaused());
    const int stoppedInputs = game.inputCount();
    const double stoppedValue = game.lastInput();
    game.handleSensorInput(21.0);
    std::thread stoppedWorker([&game]() { game.handleSensorInput(22.0); });
    stoppedWorker.join();
    waitForEvents(10);
    REQUIRE(game.inputCount() == stoppedInputs);
    REQUIRE(game.lastInput() == stoppedValue);
    game.resetGameStats();
    const QString stats = game.getGameStats();
    REQUIRE(stats.contains(QStringLiteral("elapsed_ms=0")));
    REQUIRE(stats.contains(QStringLiteral("frames=0")));
    REQUIRE(stats.contains(QStringLiteral("invalid_inputs=0")));
    REQUIRE(stats.contains(QStringLiteral("rejected_inputs=0")));
    REQUIRE(game.getScore() == 0);
    // BF-087: the score observer must see a reset, once, only after reset state.
    TestGame scoreGame;
    scoreGame.start();
    scoreGame.award(17);
    int resetSignals = 0;
    bool resetStateObserved = false;
    QObject::connect(&scoreGame, &games::GameEngine::scoreChanged, &scoreGame, [&](int score) {
        if (score == 0) {
            ++resetSignals;
            resetStateObserved = !scoreGame.isRunning() && !scoreGame.isPaused() &&
                scoreGame.getScore() == 0 && scoreGame.initializeCount() == 2;
        }
    });
    scoreGame.reset();
    REQUIRE(resetSignals == 1 && resetStateObserved);
    scoreGame.reset();
    REQUIRE(resetSignals == 1);

    // Mixed producer ordering: a direct valid GUI sample must supersede
    // earlier queued worker input, but not subsequent worker input.
    TestGame orderedGame;
    TestGame pulse;
    pulse.enableEdges();
    pulse.start();
    std::thread burstThread([&]() {
        for (int i = 0; i < 40; ++i) pulse.handleSensorInput(i);
    });
    burstThread.join();
    QCoreApplication::sendPostedEvents(&pulse, QEvent::MetaCall);
    REQUIRE(pulse.inputCount() == 32 && pulse.lastInput() == 39);
    pulse.stop();
    orderedGame.start();
    std::thread older([&]() {
        orderedGame.handleSensorInput(10.0);
        orderedGame.handleSensorInput(std::numeric_limits<double>::quiet_NaN());
    });
    older.join();
    orderedGame.handleSensorInput(20.0);
    QCoreApplication::sendPostedEvents(&orderedGame, QEvent::MetaCall);
    REQUIRE(orderedGame.inputCount() == 1 && orderedGame.lastInput() == 20.0);
    REQUIRE(orderedGame.getGameStats().contains(QStringLiteral("invalid_inputs=1")));
    std::thread earlier([&]() { orderedGame.handleSensorInput(30.0); });
    earlier.join();
    orderedGame.handleSensorInput(40.0);
    std::thread later([&]() { orderedGame.handleSensorInput(50.0); });
    later.join();
    QCoreApplication::sendPostedEvents(&orderedGame, QEvent::MetaCall);
    REQUIRE(orderedGame.inputCount() == 3 && orderedGame.lastInput() == 50.0);
    // Invalid direct input must not discard an otherwise valid worker sample.
    std::thread valid([&]() { orderedGame.handleSensorInput(60.0); });
    valid.join();
    orderedGame.handleSensorInput(std::numeric_limits<double>::infinity());
    QCoreApplication::sendPostedEvents(&orderedGame, QEvent::MetaCall);
    REQUIRE(orderedGame.inputCount() == 4 && orderedGame.lastInput() == 60.0);
    REQUIRE(orderedGame.getGameStats().contains(QStringLiteral("invalid_inputs=2")));
    orderedGame.stop();

    // BF-085: wall time is not simulation time when a GUI stall is capped.
    TestGame clockGame;
    clockGame.start();
    std::this_thread::sleep_for(std::chrono::milliseconds(350));
    clockGame.gameLoop();
    clockGame.pause();
    QImage diagnosticFrame(clockGame.size(), QImage::Format_ARGB32_Premultiplied);
    clockGame.QWidget::render(&diagnosticFrame);
    const auto clockStats = clockGame.getGameStats();
    const auto readStat = [](const QString& stats, const QString& name) -> qint64 {
        for (const auto& field : stats.split(QStringLiteral("; "))) {
            if (field.startsWith(name + QStringLiteral("="))) {
                bool ok = false;
                const auto value = field.mid(name.size() + 1).toLongLong(&ok);
                return ok ? value : -1;
            }
        }
        return -1;
    };
    qint64 requestSlot = -1;
    REQUIRE(TestGame::frameDue(0, 60, requestSlot));
    REQUIRE(!TestGame::frameDue(16666666, 60, requestSlot));
    REQUIRE(TestGame::frameDue(16666667, 60, requestSlot));
    REQUIRE(TestGame::frameDue(350000000, 60, requestSlot));
    REQUIRE(!TestGame::frameDue(350000001, 60, requestSlot));
    REQUIRE(TestGame::frameDue(350000001, 0, requestSlot));
    REQUIRE(readStat(clockStats, QStringLiteral("simulation_steps")) > 0);
    REQUIRE(readStat(clockStats, QStringLiteral("simulation_step_avg_ns")) ==
            readStat(clockStats, QStringLiteral("simulation_total_ns")) /
            readStat(clockStats, QStringLiteral("simulation_steps")));
    REQUIRE(readStat(clockStats, QStringLiteral("elapsed_ms")) >= 300);
    REQUIRE(readStat(clockStats, QStringLiteral("simulation_ms")) >= 90);
    REQUIRE(readStat(clockStats, QStringLiteral("simulation_ms")) <= 100);
    REQUIRE(readStat(clockStats, QStringLiteral("clamped_ms")) >= 200);
    REQUIRE(readStat(clockStats, QStringLiteral("timer_pumps")) == 1);
    REQUIRE(readStat(clockStats, QStringLiteral("render_frames")) >= 1);
    REQUIRE(readStat(clockStats, QStringLiteral("simulation_total_ns")) >= 0);
    REQUIRE(readStat(clockStats, QStringLiteral("simulation_max_ns")) == readStat(clockStats, QStringLiteral("simulation_total_ns")));
    REQUIRE(readStat(clockStats, QStringLiteral("render_total_ns")) >= readStat(clockStats, QStringLiteral("render_max_ns")));
    REQUIRE(readStat(clockStats, QStringLiteral("discarded_catchup_steps")) >= 0);
    // Derived diagnostic means must agree with the exact underlying counters.
    REQUIRE(readStat(clockStats, QStringLiteral("simulation_steps")) ==
            readStat(clockStats, QStringLiteral("frames")));
    REQUIRE(readStat(clockStats, QStringLiteral("render_avg_ns")) ==
            readStat(clockStats, QStringLiteral("render_total_ns")) /
                readStat(clockStats, QStringLiteral("render_frames")));
    REQUIRE(readStat(clockStats, QStringLiteral("simulation_avg_ns")) ==
            readStat(clockStats, QStringLiteral("simulation_total_ns")) /
                readStat(clockStats, QStringLiteral("timer_pumps")));
    clockGame.resetGameStats();
    for (const auto* key : {"frame_requests", "suppressed_requests", "simulation_step_avg_ns", "simulation_steps", "render_avg_ns", "simulation_avg_ns", "timer_pumps", "render_frames", "simulation_total_ns", "simulation_max_ns", "render_total_ns", "render_max_ns", "discarded_catchup_steps"}) {
        REQUIRE(readStat(clockGame.getGameStats(), QString::fromLatin1(key)) == 0);
    }
    REQUIRE(readStat(clockGame.getGameStats(), QStringLiteral("simulation_ms")) == 0);
    REQUIRE(readStat(clockGame.getGameStats(), QStringLiteral("clamped_ms")) == 0);
    clockGame.stop();

    // A synchronous stop/start within a simulation step must not attribute
    // old accumulator debt or timing counters to the freshly reset game.
    TestGame restartedPump;
    restartedPump.start();
    restartedPump.restartOnUpdate();
    std::this_thread::sleep_for(std::chrono::milliseconds(25));
    restartedPump.gameLoop();
    REQUIRE(restartedPump.isRunning() && restartedPump.initializeCount() == 2);
    REQUIRE(restartedPump.accumulator() == 0.0);
    REQUIRE(readStat(restartedPump.getGameStats(), QStringLiteral("frames")) == 0);
    REQUIRE(readStat(restartedPump.getGameStats(), QStringLiteral("timer_pumps")) == 0);
    REQUIRE(readStat(restartedPump.getGameStats(), QStringLiteral("simulation_total_ns")) == 0);
    restartedPump.stop();

    // BF-088: explicit stop is the result-delivery boundary. A base destructor
    // must not invoke application callbacks after derived state is destroyed.
    int endedCount = 0;
    int endedScore = -1;
    auto* explicitStop = new TestGame;
    QObject::connect(explicitStop, &games::GameEngine::gameEnded, &app, [&](int score) {
        ++endedCount;
        endedScore = score;
    });
    explicitStop->start();
    explicitStop->award(7);
    explicitStop->stop();
    delete explicitStop;
    REQUIRE(endedCount == 1 && endedScore == 7);

    auto* implicitDestroy = new TestGame;
    QObject::connect(implicitDestroy, &games::GameEngine::gameEnded, &app, [&](int) {
        ++endedCount;
    });
    implicitDestroy->start();
    // Caller owns the producer lifetime; no producer accesses a freed widget.
    std::thread finalProducer([&]() { implicitDestroy->handleSensorInput(11.0); });
    finalProducer.join();
    delete implicitDestroy;
    QCoreApplication::sendPostedEvents(nullptr, QEvent::MetaCall);
    REQUIRE(endedCount == 1);

    // BF-084: stress producer admission across GUI transitions. The producer
    // remains alive during the transition but is joined before opening the
    // new epoch. Calls begun by an external producer AFTER a new admission
    // epoch opens cannot be identified as stale without an external token.
    TestGame stressGame;
    stressGame.resize(320, 240);
    stressGame.start();
    for (int cycle = 0; cycle < 48; ++cycle) {
        const double oldValue = -10000.0 - cycle;
        const double newValue = 10000.0 + cycle;
        std::promise<void> initialBurst;
        auto initialBurstReady = initialBurst.get_future();
        std::atomic<bool> stopProducer{false};
        std::thread producer([&]() {
            stressGame.handleSensorInput(oldValue);
            initialBurst.set_value();
            while (!stopProducer.load(std::memory_order_acquire)) {
                stressGame.handleSensorInput(oldValue);
                stressGame.handleSensorInput(std::numeric_limits<double>::quiet_NaN());
                std::this_thread::yield();
            }
        });
        if (initialBurstReady.wait_for(std::chrono::seconds(2)) != std::future_status::ready)
            std::abort();
        const int before = stressGame.inputCount();
        if (cycle % 3 == 0) stressGame.pause();
        else if (cycle % 3 == 1) stressGame.stop();
        else stressGame.reset();

        stopProducer.store(true, std::memory_order_release);
        producer.join(); // caller owns producer lifetime; no access after destruction
        if (cycle % 3 == 0) stressGame.resume();
        else stressGame.start();
        QCoreApplication::sendPostedEvents(&stressGame, QEvent::MetaCall);
        REQUIRE(stressGame.inputCount() == before);
        REQUIRE(stressGame.lastInput() != oldValue);

        std::thread freshProducer([&]() { stressGame.handleSensorInput(newValue); });
        freshProducer.join();
        QCoreApplication::sendPostedEvents(&stressGame, QEvent::MetaCall);
        REQUIRE(stressGame.inputCount() == before + 1);
        REQUIRE(stressGame.lastInput() == newValue);
        REQUIRE(stressGame.getGameStats().contains(QStringLiteral("invalid_inputs=0")));
    }
    stressGame.stop();
    return 0;
}
