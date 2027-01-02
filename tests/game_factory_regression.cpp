#include "games/PaddleGuide.hpp"
#include "games/ArcadeArt.hpp"
#include "games/Crystal3D.hpp"
#include "games/GameFactory.hpp"
#include "games/RenderIdentity.hpp"
#include "games/ForceInputSmoothing.hpp"
#include "games/TanGame.hpp"
#include "games/FunctionTrackGame.hpp"
#include "games/TrackForceGuide.hpp"
#include "games/SinGame.hpp"
#include "games/ArkanoidGame.hpp"
#include "games/FlappyBirdGame.hpp"
#include "games/ControlGuide.hpp"
#include "games/PongGame.hpp"
#include "games/FlightGap.hpp"
#include "games/GalagaGame.hpp"
#include "games/AimGeometry.hpp"
#include "games/ArcherGame.hpp"
#include "games/CarRaceGame.hpp"
#include "car_race_rules.hpp"
#include "games/MarioGame.hpp"
#include "games/ScorchedEarthGame.hpp"
#include "games/PrecisionCraneGame.hpp"
#include "games/PulseCue.hpp"
#include "games/RhythmForceGame.hpp"
#include "games/ForceMazeGame.hpp"
#include "games/BalanceTowerGame.hpp"
#include "games/ReactionForceGame.hpp"
#include <QApplication>
#include <ctime>
#include <QPointer>
#include <QTemporaryDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QEventLoop>
#include <QImage>
#include <QPainter>
#include <QElapsedTimer>
#include <QTimer>
#include <QThread>
#include <QKeyEvent>
#include <QResizeEvent>
#include <QStringList>
#include <QSet>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <limits>
#include <memory>
#include <functional>

namespace games {
struct SinGameTestAccess
{
    static bool configurationSynchronizesGeometry(SinGame& game)
    {
        game.pause();
        game.m_phase = 0.6 - game.width() * 0.72 * game.m_frequency;
        game.setWaveformMode(0);
        game.calculateTargetY(game.width() * 0.72);
        const double before = game.m_targetY;
        game.m_previousPhase = game.m_phase - 0.1;
        game.m_previousCursorY = game.m_cursorY + 1.0;
        game.setWaveformMode(1);
        const double configured = game.m_targetY;
        game.calculateTargetY(game.width() * 0.72);
        const bool correct = std::abs(configured - before) > 1e-6 &&
            std::abs(configured - game.m_targetY) < 1e-8 &&
            game.m_previousPhase == game.m_phase &&
            game.m_previousCursorY == game.m_cursorY &&
            game.m_previousTargetY == game.m_targetY && game.inputStale();
        game.resume();
        return correct;
    }
    static bool pauseRequiresNewSample(SinGame& game)
    {
        game.handleSensorInput(50.0);
        if (!game.m_lastValidInputClock.isValid()) return false;
        game.m_comboSeconds = 3.0;
        game.m_combo = 2;
        game.m_isHit = true;
        game.m_perfectSeconds = 4.0;
        const double valid = game.m_validSignalSeconds;
        const int score = game.getScore();
        game.pause();
        if (game.m_lastValidInputClock.isValid() || game.m_isHit ||
            game.m_comboSeconds != 0.0 || game.m_combo != 0 || game.m_perfectSeconds != 0.0)
            return false;
        game.resume();
        game.update(0.05);
        if (!game.inputStale() || game.m_validSignalSeconds != valid ||
            game.getScore() != score) return false;
        game.handleSensorInput(50.0);
        game.update(0.05);
        return !game.inputStale() && game.m_validSignalSeconds > valid;
    }
    static bool rejectsCalibrationOverflow(SinGame& game)
    {
        const double limit = std::numeric_limits<double>::max();
        game.setForceCalibration(0.0, 100.0);
        game.handleSensorInput(50.0);
        game.setForceCalibration(-limit, limit);
        if (game.forceCalibrationMinimum() != 0.0 ||
            game.forceCalibrationMaximum() != 100.0 ||
            game.normalizedForce() != 0.5 || game.inputStale())
            return false;
        // A finite calibration interval can still overflow on subtraction
        // of a finite input outside the interval.
        game.setForceCalibration(-limit, -limit / 2.0);
        if (game.handleInput(limit) || !game.inputStale()) return false;
        game.setForceCalibration(0.0, 100.0);
        return game.handleInput(25.0) && !game.inputStale() &&
            game.normalizedForce() == 0.25;
    }
    static bool hidesStaleForceMeter(SinGame& game)
    {
        game.m_currentForce = 0.75;
        const int w = game.width(), h = game.height();
        const int margin = qMax(14, w / 80);
        const int meterW = qMax(12, qMin(22, w / 45));
        const int meterX = w - margin - meterW;
        const int meterY = margin + 8;
        const int meterH = qMax(80, h - 2 * margin - 92);
        const auto sample = [&]() {
            QImage frame(game.size(), QImage::Format_ARGB32_Premultiplied);
            frame.fill(Qt::transparent);
            { QPainter painter(&frame); game.render(painter); }
            return frame.pixelColor(meterX + meterW / 2, meterY + 3 * meterH / 4);
        };
        game.m_lastValidInputClock.start();
        const QColor fresh = sample();
        game.m_lastValidInputClock.invalidate();
        const QColor stale = sample();
        return fresh == QColor(245, 190, 75) && stale == QColor(28, 39, 54);
    }
    static bool staleAfterStall(SinGame& game) { return game.m_inputAge > 0.35; }
    static double coverage(const SinGame& game) { return game.m_validSignalSeconds / game.m_sessionSeconds; }
};

struct TanGameTestAccess
{
    static bool configurationSynchronizesGeometry(TanGame& game)
    {
        game.pause();
        game.m_phase = 0.6 - game.width() * 0.72 * game.m_frequency;
        game.setTangentSharpness(0.25);
        game.calculateTargetY(game.width() * 0.72);
        const double before = game.m_targetY;
        game.m_previousPhase = game.m_phase - 0.1;
        game.m_previousCursorY = game.m_cursorY + 1.0;
        game.setTangentSharpness(1.5);
        const double configured = game.m_targetY;
        game.calculateTargetY(game.width() * 0.72);
        const bool correct = std::abs(configured - before) > 1e-6 &&
            std::abs(configured - game.m_targetY) < 1e-8 &&
            game.m_previousPhase == game.m_phase &&
            game.m_previousCursorY == game.m_cursorY &&
            game.m_previousTargetY == game.m_targetY && game.inputStale();
        game.resume();
        return correct;
    }
    static bool pauseRequiresNewSample(TanGame& game)
    {
        game.handleSensorInput(50.0);
        if (!game.m_lastValidInputClock.isValid()) return false;
        game.m_trackingSeconds = 3.0;
        game.m_combo = 2;
        game.m_isHit = true;
        const double valid = game.m_validSignalSeconds;
        const int score = game.getScore();
        game.pause();
        if (game.m_lastValidInputClock.isValid() || game.m_isHit ||
            game.m_trackingSeconds != 0.0 || game.m_combo != 0)
            return false;
        game.resume();
        game.update(0.05);
        if (!game.inputStale() || game.m_validSignalSeconds != valid ||
            game.getScore() != score) return false;
        game.handleSensorInput(50.0);
        game.update(0.05);
        return !game.inputStale() && game.m_validSignalSeconds > valid;
    }
    static bool rejectsCalibrationOverflow(TanGame& game)
    {
        const double limit = std::numeric_limits<double>::max();
        game.setForceCalibration(0.0, 100.0);
        game.handleSensorInput(50.0);
        game.setForceCalibration(-limit, limit);
        if (game.forceCalibrationMinimum() != 0.0 ||
            game.forceCalibrationMaximum() != 100.0 ||
            game.normalizedForce() != 0.5 || game.inputStale())
            return false;
        // A finite calibration interval can still overflow on subtraction
        // of a finite input outside the interval.
        game.setForceCalibration(-limit, -limit / 2.0);
        if (game.handleInput(limit) || !game.inputStale()) return false;
        game.setForceCalibration(0.0, 100.0);
        return game.handleInput(25.0) && !game.inputStale() &&
            game.normalizedForce() == 0.25;
    }
    static bool hidesStaleForceMeter(TanGame& game)
    {
        game.m_currentForce = 0.75;
        const int w = game.width(), h = game.height();
        const int margin = qMax(14, w / 80);
        const int meterW = qMax(12, qMin(22, w / 45));
        const int meterX = w - margin - meterW;
        const int meterY = margin + 8;
        const int meterH = qMax(80, h - 2 * margin - 92);
        const auto sample = [&]() {
            QImage frame(game.size(), QImage::Format_ARGB32_Premultiplied);
            frame.fill(Qt::transparent);
            { QPainter painter(&frame); game.render(painter); }
            return frame.pixelColor(meterX + meterW / 2, meterY + 3 * meterH / 4);
        };
        game.m_lastValidInputClock.start();
        const QColor fresh = sample();
        game.m_lastValidInputClock.invalidate();
        const QColor stale = sample();
        return fresh == QColor(245, 190, 75) && stale == QColor(28, 39, 54);
    }
    static double coverage(const TanGame& game) { return game.m_validSignalSeconds / game.m_sessionSeconds; }
    static bool gateStatesDistinct(TanGame& game)
    {
        game.m_targetY = 240.0;
        game.m_cursorY = 100.0;
        game.m_tolerance = 48.0;
        auto sample = [&]() {
            QImage frame(game.size(), QImage::Format_ARGB32_Premultiplied);
            frame.fill(Qt::transparent);
            { QPainter painter(&frame); game.render(painter); }
            return frame.pixelColor(qRound(game.width() * 0.72) + 14, 260);
        };
        game.m_nearAsymptote = false;
        game.m_lastValidInputClock.start();
        const QColor fresh = sample();
        game.m_nearAsymptote = true;
        const QColor excluded = sample();
        game.m_lastValidInputClock.invalidate();
        const QColor stale = sample();
        return fresh != excluded && fresh != stale && excluded != stale;
    }
    static bool rendersShortArcAcrossWrap(TanGame& game)
    {
        constexpr double pi = 3.14159265358979323846;
        // Hold cursor/target positions constant: isolate phase interpolation.
        game.m_previousCursorY = game.m_cursorY;
        game.m_previousTargetY = game.m_targetY;
        game.m_previousPhase = -pi + 0.1;
        game.m_phase = pi - 0.1;
        QImage interpolated(game.size(), QImage::Format_ARGB32_Premultiplied);
        interpolated.fill(Qt::transparent);
        {
            QPainter painter(&interpolated);
            game.renderInterpolated(painter, 0.5);
        }
        if (game.m_phase != pi - 0.1) return false;
        // Reference midpoint is near the wrap boundary, not phase zero.
        QImage reference(game.size(), QImage::Format_ARGB32_Premultiplied);
        reference.fill(Qt::transparent);
        game.m_phase = -pi;
        {
            QPainter painter(&reference);
            game.render(painter);
        }
        game.m_phase = pi - 0.1;
        return interpolated == reference;
    }

    static bool staleAfterStall(TanGame& game)
    {
        return game.m_inputAge > 0.35;
    }

    static void perfectStep(TanGame& game)
    {
        game.m_inputAge = 0.0;
        game.m_lastValidInputClock.start();
        game.m_tolerance = 1e9;
        game.update(0.1);
    }
};

struct FunctionTrackGameTestAccess
{
    static double target(const FunctionTrackGame& game, double x) { return game.targetAt(x); }
    static void elapsed(FunctionTrackGame& game, double value) { game.m_elapsed = value; }
    static double elapsed(const FunctionTrackGame& game) { return game.m_elapsed; }
    static double phase(const FunctionTrackGame& game) { return game.m_phase; }
    static double tolerance(const FunctionTrackGame& game) { return game.toleranceFraction(); }
    static bool stale(const FunctionTrackGame& game) { return game.inputStale(); }
    static bool widthChangesSynchronizePresentation(FunctionTrackGame& game)
    {
        game.pause();
        game.m_phase = 0.0;
        game.m_elapsed = 1.0;
        game.setTrackWidth(0.12);
        const double before = game.m_targetY;
        game.setTrackWidth(0.48);
        const auto synchronized = [&]() {
            return std::abs(game.m_targetY - game.targetAt(game.width() * 0.72)) < 1e-8 &&
                game.m_previousTargetY == game.m_targetY &&
                game.m_previousCursorY == game.m_cursorY &&
                game.m_previousPhase == game.m_phase;
        };
        bool correct = std::abs(game.m_targetY - before) > 1e-6 && synchronized();
        game.setSinusWidth(0.22);
        correct = correct && synchronized();
        game.setTangentWidth(0.24);
        correct = correct && synchronized();
        game.setTrapezoidWidth(0.26);
        correct = correct && synchronized();
        const double target = game.m_targetY;
        game.setTrackWidth(std::numeric_limits<double>::quiet_NaN());
        correct = correct && game.m_targetY == target && synchronized() && game.inputStale();
        game.resume();
        return correct;
    }
    static bool resizePreservesFrozenGeometry(FunctionTrackGame& game)
    {
        game.pause();
        game.m_cursorY = game.height() * 0.75;
        game.m_previousCursorY = game.height() * 0.70;
        const double phase = game.m_phase;
        const double elapsed = game.m_elapsed;
        const int score = game.getScore();
        const QSize old = game.size();
        game.resize(320, 240);
        QResizeEvent event(game.size(), old);
        game.resizeEvent(&event);
        const double target = game.targetAt(game.width() * 0.72);
        const bool correct = std::abs(game.m_cursorY - 180.0) < 1e-8 &&
            game.m_previousCursorY == game.m_cursorY &&
            std::abs(game.m_targetY - target) < 1e-8 &&
            game.m_previousTargetY == game.m_targetY &&
            game.m_previousPhase == phase &&
            game.m_phase == phase && game.m_elapsed == elapsed &&
            game.getScore() == score && game.inputStale() && game.isPaused();
        game.resume();
        return correct;
    }
    static bool pauseRequiresNewSample(FunctionTrackGame& game)
    {
        game.handleSensorInput(50.0);
        if (!game.m_lastValidInputClock.isValid()) return false;
        const double elapsed = game.m_elapsed;
        const double phase = game.m_phase;
        const int score = game.getScore();
        game.pause();
        if (game.m_lastValidInputClock.isValid()) return false;
        game.resume();
        game.update(0.05);
        if (!game.inputStale() || game.m_elapsed != elapsed ||
            game.m_phase != phase || game.getScore() != score)
            return false;
        game.handleSensorInput(50.0);
        game.update(0.05);
        return !game.inputStale() && game.m_elapsed > elapsed;
    }
    static bool gateStatesDistinct(FunctionTrackGame& game)
    {
        game.m_targetY = 240.0;
        game.m_cursorY = 100.0;
        auto sample = [&]() {
            QImage frame(game.size(), QImage::Format_ARGB32_Premultiplied);
            frame.fill(Qt::transparent);
            { QPainter painter(&frame); game.render(painter); }
            return frame.pixelColor(qRound(game.width() * 0.72) + 14, 260);
        };
        game.m_lastValidInputClock.start();
        const QColor fresh = sample();
        game.m_lastValidInputClock.invalidate();
        return fresh != sample();
    }
};

struct MarioGameTestAccess
{
    static bool interpolatedObjects(MarioGame& game)
    {
        using Obstacle = MarioGame::Obstacle;
        const Obstacle removed{QRectF(25, 160, 20, 40), Obstacle::SPIKE, false, 1};
        const Obstacle oldPipe{QRectF(280, 160, 30, 60), Obstacle::PIPE, false, 2};
        const Obstacle pipe{QRectF(240, 160, 30, 60), Obstacle::PIPE, false, 2};
        const Obstacle gap{QRectF(450, 350, 50, 130), Obstacle::GAP, false, 3};
        game.m_previousObstacles = {removed, oldPipe};
        game.m_obstacles = {pipe, gap};
        game.m_previousClouds = {{QPointF(10, 52), 1.0, 40, 4}};
        game.m_clouds = {{QPointF(540, 52), 1.0, 40, 4}};
        const auto snapshot = [&](double alpha) {
            QImage frame(game.size(), QImage::Format_ARGB32_Premultiplied);
            frame.fill(Qt::transparent);
            QPainter painter(&frame);
            game.renderClouds(painter, alpha);
            game.renderObstacles(painter, alpha);
            painter.end();
            return frame;
        };
        for (double alpha : {0.0, 0.25, 0.5, 0.75, 1.0}) {
            const auto actual = snapshot(alpha);
            if (game.m_obstacles.at(0).rect != pipe.rect ||
                game.m_obstacles.at(1).rect != gap.rect ||
                game.m_clouds.at(0).pos != QPointF(540, 52)) return false;
            game.m_obstacles[0].rect.moveLeft(280 - 40 * alpha);
            const auto expected = snapshot(1.0);
            game.m_obstacles[0] = pipe;
            if (actual != expected) return false;
        }
        return true;
    }
    static void step(MarioGame& game) { game.update(0.05); }
    static double spawnInterval(const MarioGame& game) { return game.m_obstacleSpawnInterval; }
    static void levelUp(MarioGame& game) { game.increaseDifficulty(); }
    static bool directInput(MarioGame& game, double force) { return game.handleInput(force); }
    static double collectibleTravel(MarioGame& game)
    {
        game.m_collectibles.clear();
        MarioGame::Collectible item{QRectF(game.width() - 60.0, 10.0, 20.0, 20.0),
            MarioGame::Collectible::COIN, 0.0};
        game.m_collectibles.append(item);
        game.updateCollectibles(0.1);
        return item.rect.x() - game.m_collectibles.first().rect.x();
    }
    static bool edgeJump(MarioGame& game) {
        for (int frames : {5,15}) {
            game.initPlayer();
            game.handleInput(0);
            game.m_obstacles.push_back({game.m_player.body, MarioGame::Obstacle::GAP, false});
            for (int i=0; i<frames; ++i) game.updatePlayer(0.01);
            game.handleInput(60);
            game.m_obstacles.clear();
            if (game.playerVerticalVelocity() >= 0 || game.doubleJumpAvailable() != (frames == 5)) return false;
            game.handleInput(0);
            game.handleInput(60);
            if (game.doubleJumpAvailable()) return false;
            game.handleInput(0);
            game.initPlayer();
            game.handleInput(0);
            game.handleInput(60);
            game.updatePlayer(0.05);
            game.m_obstacles.push_back({game.m_player.body, MarioGame::Obstacle::GAP, false});
            for (int i=0; i<frames; ++i) game.updatePlayer(0.01);
            game.handleInput(0);
            game.m_obstacles.clear();
            if (game.playerCharging() || game.playerOnGround()) return false;
            if ((game.playerVerticalVelocity()<0) != (frames==5)) return false;
            if (frames==5 && !game.doubleJumpAvailable()) return false;
        }
        game.initPlayer();
        return true;
    }
    static bool landingCharge(MarioGame& game) {
        for (int mode = 0; mode < 3; ++mode) {
            game.initPlayer();
            game.handleInput(0);
            game.m_player.isOnGround = false;
            game.m_player.doubleJumpAvailable = false;
            game.m_player.velocityY = 100;
            game.m_player.body.translate(0, mode == 2 ? -40 : -1);
            game.handleInput(60);
            if (mode == 1) game.handleInput(0);
            for (int i = 0; i < 40 && !game.playerOnGround(); ++i)
                game.updatePlayer(0.01);
            if (!game.playerOnGround() || game.playerCharging() != (mode == 0)) return false;
            if (mode == 0) {
                game.updatePlayer(0.02);
                if (game.jumpCharge() <= 0) return false;
                game.handleInput(0);
                if (game.playerOnGround() || !game.doubleJumpAvailable()) return false;
            }
        }
        game.initPlayer();
        return true;
    }
    static bool finalCollisionFreezesEnemies(MarioGame& game)
    {
        game.m_lives = 1;
        game.m_invulnerabilityRemaining = 0.0;
        game.m_obstacles.clear();
        game.m_enemies.clear();
        game.m_obstacles.append(MarioGame::Obstacle{game.m_player.body.adjusted(-20,-20,20,20),
            MarioGame::Obstacle::PIPE, false});
        const MarioGame::Enemy enemy{QRectF(game.width() - 60.0, 10.0, 20.0, 20.0),
            MarioGame::Enemy::GOOMBA, 0.0, true};
        game.m_enemies.append(enemy);
        game.update(0.01);
        return !game.isRunning() && game.m_enemies.size() == 1 &&
            game.m_enemies.first().rect == enemy.rect && game.m_enemies.first().phase == 0.0;
    }
};

struct ArkanoidGameTestAccess
{
    static void resizeGeometry(ArkanoidGame& game, int width, int height)
    {
        const QSize old = game.size();
        game.resize(width, height);
        QResizeEvent event(game.size(), old);
        game.resizeEvent(&event);
    }
    static bool recoveryServe(ArkanoidGame& game)
    {
        game.handleInput(50);
        game.m_ballPosition.setY(game.height()+game.m_ballRadius+10);
        game.update(0.004);
        if (game.m_lives!=2 || game.m_serveDelayRemaining!=1.0) return false;
        game.m_inputClock.invalidate();
        game.update(0.1);
        if (game.m_serveDelayRemaining!=1.0) return false;
        game.handleInput(80);
        game.update(0.1);
        if (game.m_ballPosition.x()!=game.m_paddle.center().x() ||
            game.m_ballPosition.x()<=game.width()/2.0 || game.m_ballVelocity.x()>=0) return false;
        const double speedX=std::abs(game.m_ballVelocity.x());
        game.handleInput(20);
        game.update(0.1);
        if(game.m_ballVelocity.x()!=speedX) return false;
        const double startY=game.m_ballPosition.y();
        for(int i=0;i<10;++i){
            game.handleInput(80);
            game.update(0.1);
        }
        return game.m_ballPosition.y()<startY && game.m_lives==2 && game.m_ballVelocity.x()<0;
    }
    static bool paddleFits(const ArkanoidGame& game)
    {
        return game.m_paddle.left() >= 0.0 && game.m_paddle.right() <= game.width() &&
            game.m_paddle.top() >= 0.0 && game.m_paddle.bottom() <= game.height();
    }
    static double speed(const ArkanoidGame& game) { return game.m_ballSpeed; }
    static void levelUp(ArkanoidGame& game) { game.advanceLevel(); }
    static void step(ArkanoidGame& game, double dt) { game.update(dt); }
    static bool freezesInCompactViewport(ArkanoidGame& game)
    {
        const auto position = game.m_ballPosition;
        const int score = game.getScore(), lives = game.m_lives, level = game.m_level;
        game.update(0.1);
        return game.m_ballPosition == position && game.getScore() == score &&
            game.m_lives == lives && game.m_level == level;
    }
    static bool noPhantomBrickAfterPaddleBounce(ArkanoidGame& game)
    {
        game.m_currentForce = 0.5;
        game.fitPaddle(game.width()/2.0, game.size());
        game.m_ballPosition = QPointF(game.m_paddle.center().x(), game.m_paddle.top()-game.m_ballRadius-0.5);
        game.m_ballVelocity = QPointF(0.0,200.0);
        game.m_bricks.clear();
        ArkanoidGame::Brick brick;
        brick.rect = QRectF(game.m_paddle.center().x()-2.0,game.m_paddle.top()+0.1,4.0,4.0);
        game.m_bricks.push_back(brick);
        const int score = game.getScore();
        game.updatePhysicsStep(0.01);
        return game.m_ballVelocity.y() < 0 && game.getScore() == score && game.m_bricks.front().active;
    }
};

struct GalagaGameTestAccess
{
    static bool emptyPulseKeepsControl(GalagaGame& game)
    {
        game.m_specialCharges = 0;
        game.m_inputClock.invalidate();
        game.m_force = 0.5;
        game.handleTimedInput(100, 2000000000ULL);
        return !game.m_specialGestureActive && game.m_force > 0.5;
    }
    static double elapsed(const GalagaGame& game) { return game.m_elapsed; }
    static void step(GalagaGame& game) { game.update(0.1); }
    static bool resizeScalesMovingActors(GalagaGame& game)
    {
        game.m_projectiles = {
            {QRectF(100, 120, 4, 12), 80.0, -440.0, true},
            {QRectF(200, 150, 5, 11), -60.0, 190.0, false}};
        game.m_powerUps = {{QRectF(300, 180, 16, 16), 1, 80.0}};
        const auto oldShots = game.m_projectiles;
        const auto oldPowerUp = game.m_powerUps.first();
        const QSize old = game.size();
        game.resize(1280, 720);
        QResizeEvent event(game.size(), old);
        game.resizeEvent(&event);
        for (int i = 0; i < oldShots.size(); ++i) {
            const auto& before = oldShots.at(i);
            const auto& after = game.m_projectiles.at(i);
            if (after.rect != QRectF(before.rect.x() * 2.0, before.rect.y() * 1.5,
                                    before.rect.width() * 2.0, before.rect.height() * 1.5) ||
                after.velocityX != before.velocityX * 2.0 ||
                after.velocityY != before.velocityY * 1.5 ||
                after.fromPlayer != before.fromPlayer)
                return false;
        }
        const auto& item = game.m_powerUps.first();
        return item.rect == QRectF(600, 270, 32, 24) &&
               item.velocity == oldPowerUp.velocity * 1.5 &&
               item.type == oldPowerUp.type;
    }
    static bool protectsAgainstMultipleHits(GalagaGame& game)
    {
        game.m_fireCooldown = 10.0;
        game.m_enemyFireCooldown = 10.0;
        auto hit = [&game](int count) {
            game.handleSensorInput(50.0);
            const QRectF contact(game.m_player.center() - QPointF(2, 2), QSizeF(4, 4));
            for (int i = 0; i < count; ++i)
                game.m_projectiles.append(GalagaGame::Projectile{contact, 0.0, 0.0, false});
            game.update(0.1);
        };
        hit(2);
        if (game.livesRemaining() != 2 || game.hitProtectionRemaining() <= 0.0) return false;
        hit(1);
        if (game.livesRemaining() != 2) return false;
        for (int i = 0; i < 13; ++i) {
            game.handleSensorInput(50.0);
            game.update(0.1);
        }
        if (game.hitProtectionRemaining() != 0.0) return false;
        hit(1);
        return game.livesRemaining() == 1 && game.isRunning();
    }
    static bool disconnectCancelsGesture(GalagaGame& game)
    {
        game.handleSensorInput(98.0);
        if (!game.m_specialGestureActive || !game.m_inputClock.isValid()) return false;
        // Simulate a qualified hold without relying on wall-clock sleeps.
        game.m_specialGestureSeconds = 0.6;
        const int charges = game.specialCharges();
        game.disconnectSerial();
        const bool immediatelyCleared = !game.m_specialGestureActive &&
            !game.m_inputClock.isValid() && !game.m_sensorInputValid &&
            game.m_specialGestureSeconds == 0.0;
        // A fresh low sample can arrive before the next simulation tick.
        game.handleSensorInput(20.0);
        return immediatelyCleared && game.specialCharges() == charges &&
            !game.m_specialGestureActive && game.m_sensorInputValid;
    }
};
struct ArcherGameTestAccess
{
    static QRectF target(const ArcherGame& game) { return game.m_target; }
    static void step(ArcherGame& game) { game.update(0.1); }
    static bool replacementDoesNotInterpolateOldArrow(ArcherGame& game)
    {
        game.handleSensorInput(50.0);
        game.m_arrows.clear();
        // One arrow exits and a different arrow is fired in the same step.
        game.m_arrows.push_back(ArcherGame::Arrow{
            QPointF(game.width() - 1.0, 100.0), QPointF(100.0, 0.0), true});
        game.m_fireCooldown = 0.0;
        game.update(0.01 * 2.0);
        if (game.m_arrows.size() != 1 || game.m_previousArrowPositions.size() != 0 ||
            game.shotsFired() != 1 || game.missedShots() != 1)
            return false;
        const QPointF current = game.m_arrows.first().position;
        if (current.x() >= game.width() * 0.5) return false;
        // The next stable step restores normal interpolation.
        game.handleSensorInput(50.0);
        game.update(0.01);
        return game.m_arrows.size() == 1 && game.m_previousArrowPositions.size() == 1 &&
            game.m_previousArrowPositions.first() == current;
    }
    static bool ballisticStep(ArcherGame& game) {
        game.m_target = QRectF(500,190,20,20);
        game.m_targetSpeed = 0.0;
        game.m_fireCooldown = 10.0;
        game.m_gravity = 100.0;
        game.m_arrows.clear();
        game.m_arrows.push_back(ArcherGame::Arrow{QPointF(100,100), QPointF(200,10), true});
        game.update(0.1);
        if (game.m_arrows.size() != 1) return false;
        const auto& arrow = game.m_arrows.front();
        return std::abs(arrow.position.x()-120.0) < 1e-8 &&
               std::abs(arrow.position.y()-101.5) < 1e-8 &&
               std::abs(arrow.velocity.y()-20.0) < 1e-8;
    }
    static bool movingTargetContact(ArcherGame& game) {
        game.m_target = QRectF(290,190,20,20);
        game.m_targetSpeed = 400.0;
        game.m_targetDirection = 1.0;
        game.m_gravity = 0.0;
        game.m_fireCooldown = 10.0;
        game.m_arrows.clear();
        // Both pass through the moving target, but only one can hit this epoch.
        game.m_arrows.push_back(ArcherGame::Arrow{QPointF(260,220), QPointF(800,0), true});
        game.m_arrows.push_back(ArcherGame::Arrow{QPointF(260,220), QPointF(800,0), true});
        const int before = game.getScore();
        game.update(0.1);
        return game.getScore() > before && game.getScore() <= before + 30 &&
               game.m_arrows.size() == 1 && game.m_previousTarget == game.m_target;
    }
    static bool fullFlight(ArcherGame& game, int band) {
        game.handleSensorInput(84.0); // -0.5 radians from the bow
        game.m_targetSpeed = 0;
        game.m_fireCooldown = 0;
        game.fireArrow();
        if (game.m_arrows.size() != 1) return false;
        const auto arrow = game.m_arrows.first();
        const double t = (game.m_target.center().x() - arrow.position.x()) / arrow.velocity.x();
        const double y = arrow.position.y() + arrow.velocity.y()*t + game.m_gravity*t*t/2;
        game.m_target.moveCenter(QPointF(game.m_target.center().x(), y + band*.20*game.m_target.height()));
        for (int i = 0; i < 240 && !game.m_arrows.isEmpty(); ++i)
            game.update(1.0 / 240);
        return game.getScore() == 30 - 10*band && game.m_arrows.isEmpty();
    }
    static bool directionalMiss(ArcherGame& game) {
        game.handleInput(50);
        game.m_target = QRectF(290,190,20,20);
        game.m_targetSpeed = game.m_gravity = 0;
        game.m_fireCooldown = 2;
        const int before=game.m_missedShots;
        for (int side : {-1,1}) {
            game.m_arrows.push_back(ArcherGame::Arrow{QPointF(270,200+30*side),QPointF(400,0),true});
            game.update(.1);
            if (!game.m_arrows.isEmpty() || game.m_shotFeedback !=
                (side<0 ? QStringLiteral("Za wysoko") : QStringLiteral("Za nisko"))) return false;
        }
        return game.m_missedShots==before+2;
    }
    static bool contactScore(ArcherGame& game) {
        game.m_target = QRectF(290,190,20,20);
        game.m_targetSpeed = 0.0;
        game.m_gravity = 0.0;
        for (int band = 0; band < 3; ++band) {
            game.m_target = QRectF(290,190,20,20);
            game.m_targetSpeed = 0.0;
            game.m_arrows.clear();
            game.m_arrows.push_back(ArcherGame::Arrow{QPointF(270,200 + band*4), QPointF(400,0), true});
            const int before = game.getScore();
            game.update(0.1);
            if (game.getScore() != before + 30 - band*10 || !game.m_arrows.isEmpty()) return false;
        }
        return true;
    }
};
struct ScorchedEarthGameTestAccess
{
    static bool turnFeedback(ScorchedEarthGame& game)
    {
        if (!game.turnLabel().contains(QStringLiteral("sygnał"))) return false;
        game.handleSensorInput(40);
        if (!game.turnLabel().startsWith(QStringLiteral("Strzał za"))) return false;
        const auto preview = game.launchState(true);
        if (game.activeProjectileCount() != 0) return false;
        game.fireProjectile(true);
        if (game.activeProjectileCount()!=1 || preview.velocity != game.m_projectiles.first().velocity ||
            !game.turnLabel().contains(QStringLiteral("w locie"))) return false;
        game.handleSensorInput(80);
        injectHit(game,true);
        if (game.m_lastAngle != 41.0 || !game.m_lastResult.contains(QStringLiteral("Trafienie")) ||
            game.turnLabel()!=QStringLiteral("Ruch przeciwnika")) return false;
        injectHit(game,false);
        return !game.m_lastResult.isEmpty() && game.turnLabel().startsWith(QStringLiteral("Strzał za"));
    }
    static void step(ScorchedEarthGame& game) { game.update(0.1); }
    static void injectHit(ScorchedEarthGame& game, bool playerOwned)
    {
        game.handleSensorInput(50.0);
        game.m_gravity = 0.0;
        game.m_wind = 0.0;
        game.m_playerTurn = false;
        const QPointF target = playerOwned ? game.m_enemyTank.center() : game.m_playerTank.center();
        game.m_projectiles.clear();
        game.m_projectiles.append(ScorchedEarthGame::Projectile{target, QPointF(), playerOwned, true});
        game.update(0.01);
    }
    static bool advancesRoundOnce(ScorchedEarthGame& game)
    {
        game.m_playerHealth = 90;
        const int initialScore = game.getScore();
        for (int i = 1; i <= 3; ++i) {
            injectHit(game, true);
            if (game.currentRound() != 1 || game.enemyHealth() != 100 - 25 * i ||
                game.getScore() != initialScore + 25 * i || game.activeProjectileCount() != 0)
                return false;
        }
        injectHit(game, true);
        if (game.currentRound() != 2 || game.enemyHealth() != 100 ||
            game.playerHealth() != 100 || game.getScore() != initialScore + 200 ||
            game.activeProjectileCount() != 0 || game.m_playerTurn ||
            std::abs(game.m_wind - std::sin(1.4) * 34.0) > 1e-8)
            return false;
        // A later tick cannot score the same shell again.
        game.update(0.01);
        return game.currentRound() == 2 && game.getScore() == initialScore + 200;
    }
    static bool terminalHitClearsBeforeEndSignal(ScorchedEarthGame& game)
    {
        game.m_playerHealth = 25;
        int ended = 0;
        bool clean = false;
        const auto connection = QObject::connect(&game, &GameEngine::gameEnded, &game,
            [&](int) {
                ++ended;
                clean = game.activeProjectileCount() == 0 &&
                        game.m_previousProjectilePositions.isEmpty() && game.playerHealth() == 0;
            });
        injectHit(game, false);
        game.update(0.01);
        QObject::disconnect(connection);
        return ended == 1 && clean && !game.isRunning() &&
               game.activeProjectileCount() == 0;
    }
    static bool detectsCurvedSweepWithZeroChord(ScorchedEarthGame& game)
    {
        // Deliberately exaggerated synthetic curvature: endpoints coincide,
        // but the midpoint passes through the target. No gameplay setting changes.
        game.handleSensorInput(50.0);
        game.m_wind = 0.0;
        game.m_gravity = 16000.0;
        game.m_enemyTank = QRectF(280.0, 100.0, 40.0, 20.0);
        game.m_terrain.clear();
        game.m_terrain << QPointF(0.0, 400.0) << QPointF(640.0, 400.0);
        game.m_playerTurn = false;
        game.m_projectiles.clear();
        game.m_projectiles.append(ScorchedEarthGame::Projectile{
            QPointF(300.0, 134.0), QPointF(0.0, -800.0), true, true});
        const int score = game.getScore();
        game.update(0.1);
        return game.activeProjectileCount() == 0 &&
            game.enemyHealth() == 75 && game.getScore() == score + 25;
    }
    static double delay(const ScorchedEarthGame& game) { return game.m_playerShotDelay; }
    static bool ballisticStep(ScorchedEarthGame& game) {
        game.m_projectiles.clear();
        game.m_wind=0.0;
        game.m_gravity=200.0;
        game.m_projectiles.push_back(ScorchedEarthGame::Projectile{QPointF(300,100),QPointF(50,0),true,true});
        game.update(0.1);
        return game.m_projectiles.size()==1 &&
            std::abs(game.m_projectiles.first().position.x()-305.0)<1e-8 &&
            std::abs(game.m_projectiles.first().position.y()-101.0)<1e-8 &&
            std::abs(game.m_projectiles.first().velocity.y()-20.0)<1e-8;
    }
};
struct PongGameTestAccess
{
    static bool pauseRequiresFreshSample(PongGame& game)
    {
        game.handleSensorInput(50.0);
        game.m_serveDelayRemaining = 0.0;
        game.m_ballPos = QPointF(game.width() * 0.5, game.height() * 0.5);
        game.m_ballVel = QPointF(100.0, 0.0);
        const auto position = game.m_ballPos;
        const int score = game.getScore();
        if (!game.hasFreshSensorInput()) return false;
        game.pause();
        game.update(0.05);
        if (game.hasFreshSensorInput() || game.m_ballPos != position ||
            game.getScore() != score) return false;
        game.resume();
        game.update(0.05);
        if (game.m_ballPos != position || game.getScore() != score) return false;
        game.handleSensorInput(50.0);
        game.update(0.05);
        return game.hasFreshSensorInput() && game.m_ballPos.x() > position.x();
    }
    static bool preservesMatchOnDifficultyChange(PongGame& game)
    {
        game.m_playerScore = 3;
        game.m_aiScore = 2;
        game.setScore(30);
        const auto pos = game.m_ballPos;
        const auto velocity = game.m_ballVel;
        game.setDifficultyLevel(4);
        return game.m_playerScore == 3 && game.m_aiScore == 2 && game.getScore() == 30 &&
            game.m_ballPos == pos && game.m_ballVel == velocity;
    }
    static bool rejectsEarlyCornerBounce(PongGame& game)
    {
        const double maxY = qMax(0.0, static_cast<double>(game.height()) - game.m_paddleHeight);
        game.m_currentForce = 50.0;
        game.m_leftPaddleY = static_cast<float>(maxY * 0.5);
        game.m_leftPaddle = QRectF(game.m_paddleMargin, game.m_leftPaddleY,
                                   game.m_paddleWidth, game.m_paddleHeight);
        const double faceX = game.m_leftPaddle.right() + game.m_ballRadius;
        const double impactY = game.m_leftPaddle.top() - game.m_ballRadius * 0.5;
        game.m_ballPos = QPointF(faceX - 2.0, impactY);
        game.m_ballVel = QPointF(-200.0, 0.0);
        game.checkCollisions(QPointF(faceX + 2.0, impactY));
        return game.m_ballVel.x() < 0.0;
    }

    static bool bouncesAtVisibleSideContact(PongGame& game)
    {
        const double maxY = qMax(0.0, static_cast<double>(game.height()) - game.m_paddleHeight);
        game.m_currentForce = 50.0;
        game.m_leftPaddleY = static_cast<float>(maxY * 0.5);
        game.m_leftPaddle = QRectF(game.m_paddleMargin, game.m_leftPaddleY,
                                   game.m_paddleWidth, game.m_paddleHeight);
        const double faceX = game.m_leftPaddle.right() + game.m_ballRadius;
        const double impactY = game.m_leftPaddle.center().y();
        game.m_ballPos = QPointF(faceX - 2.0, impactY);
        game.m_ballVel = QPointF(-200.0, 0.0);
        game.checkCollisions(QPointF(faceX + 2.0, impactY));
        return game.m_ballVel.x() > 0.0 &&
               std::abs(game.m_ballPos.x() - faceX) < 1e-6;
    }
};

struct PrecisionCraneGameTestAccess
{
    static double obstacleClock(const PrecisionCraneGame& game) { return game.m_obstacleClock; }
    static void step(PrecisionCraneGame& game) { game.update(0.1); }
    static bool collideWithFirstObstacle(PrecisionCraneGame& game)
    {
        game.m_obstacleClock = 1.25; // Non-zero phase: the container has moved along its track.
        const QRectF obstacle = game.obstacleRect(0);
        game.configureCargo();
        game.m_loadAttached = true;
        game.m_sway = 0.0;
        game.m_carriageX = obstacle.center().x();
        game.m_hookY = obstacle.top() - 18.0;
        return game.processObstacleCollision();
    }

    static double firstObstacleXAt(PrecisionCraneGame& game, double seconds)
    {
        game.m_obstacleClock = seconds;
        return game.obstacleRect(0).left();
    }

    static void deliverAtTarget(PrecisionCraneGame& game)
    {
        game.configureCargo();
        game.m_loadAttached = true;
        game.m_sway = 0.0;
        game.m_carriageX = game.targetRect().center().x();
        game.m_hookY = game.floorY() - game.cargoRect().height() - 18.0;
        game.deliverOrDropLoad();
    }
};

struct BalanceTowerGameTestAccess
{
    static void advance(BalanceTowerGame& game, double deltaTime) { game.update(deltaTime); }
    static double targetPositionGoal(const BalanceTowerGame& game) { return game.m_targetPositionGoal; }
    static void placeBlock(BalanceTowerGame& game) { game.placeBlock(); }
};

struct ForceMazeGameTestAccess
{
    static void advance(ForceMazeGame& game, double deltaTime) { game.update(deltaTime); }
    static void completeLevel(ForceMazeGame& game) { game.completeLevel(); }
    static bool recovery(ForceMazeGame& game) {
        for (int level=1; level<=game.kCampaignLevels; ++level) {
            game.m_level=level;
            int previous=4;
            bool left=false, right=false;
            for (int row=0; row<game.kRowsPerLevel; ++row) {
                const int center=game.corridorCenter(row);
                if (std::abs(center-previous)>1 || center<1 || center>7) return false;
                left |= center<4;
                right |= center>4;
                previous=center;
            }
            if (!left || !right) return false;
        }
        game.m_level=1;
        game.handleInput(20);
        game.reachCheckpoint(5);
        game.m_lastProcessedRow=10;
        game.m_playerColumn=1;
        game.processRowCrossing(10);
        game.handleInput(95);
        game.update(.1);
        if (!game.awaitingNeutral() || game.progressRows()!=5 || game.m_checkpoints!=1) return false;
        game.handleInput(20);
        return game.hasFreshSignal() && game.targetColumn()==game.corridorCenter(5);
    }
    static bool contact(ForceMazeGame& game) {
        const int row = 2; // first gem in level one
        game.m_playerColumn = game.corridorCenter(row) + .35;
        game.processRowCrossing(row);
        if (game.m_crystals != 0) return false;
        game.m_playerColumn = game.corridorCenter(row) + .20;
        game.processRowCrossing(row);
        game.processRowCrossing(row);
        return game.m_crystals == 1;
    }
    static void collectCrystal(ForceMazeGame& game, int row) { game.collectCrystal(row); }
};

struct RhythmForceGameTestAccess
{
    static QString status(const RhythmForceGame& game) { return game.m_status; }

    static double beatTime(const RhythmForceGame& game, int beat)
    {
        return RhythmForceGame::kLeadInSeconds +
            static_cast<double>(beat - 1) * game.beatIntervalSeconds();
    }

    static double targetForce(const RhythmForceGame& game, int beat)
    {
        return game.targetForceForBeat(beat);
    }

    static void beginPulse(RhythmForceGame& game, double onset, double peak)
    {
        game.m_songTime = onset;
        game.m_inputAge = 0.0;
        game.m_inputClock.start();
        game.m_hasSensorSample = true;
        game.m_awaitingNeutral = false;
        game.m_pulseActive = false;
        game.handleInput(peak);
    }

    static void releasePulse(RhythmForceGame& game)
    {
        game.m_inputAge = 0.0;
        game.m_inputClock.start();
        game.handleInput(0.0);
    }

    static void emitPulse(RhythmForceGame& game, double onset, double duration, double peak)
    {
        game.m_songTime = onset;
        game.m_inputAge = 0.0;
        game.m_inputClock.start();
        game.m_hasSensorSample = true;
        game.m_awaitingNeutral = false;
        game.m_pulseActive = false;
        game.handleInput(peak);
        game.m_pulseElapsed = duration;
        game.m_songTime += duration;
        game.m_inputAge = 0.0;
        game.m_inputClock.start();
        game.handleInput(0.0);
    }

    static void advance(RhythmForceGame& game, double deltaTime)
    {
        game.update(deltaTime);
    }

    static void setFinalBeat(RhythmForceGame& game)
    {
        game.m_nextBeatIndex = RhythmForceGame::kRoundBeats;
    }

    static void setClock(RhythmForceGame& game, double songTime)
    {
        game.m_songTime = songTime;
        game.m_inputAge = 0.0;
        game.m_inputClock.start();
        game.m_hasSensorSample = true;
        game.m_awaitingNeutral = false;
        game.m_pulseActive = false;
    }
};

struct CarRaceGameTestAccess
{
    static bool trafficInterpolationPreservesIdentity(CarRaceGame& game)
    {
        const CarRaceGame::Obstacle removed{QRectF(250, 191, 40, 65), 1, false, false, 1};
        const CarRaceGame::Obstacle before{QRectF(250, 180, 40, 65), 1, false, false, 2};
        const CarRaceGame::Obstacle after{QRectF(250, 200, 40, 65), 1, false, false, 2};
        const CarRaceGame::Obstacle spawned{QRectF(250, 30, 40, 65), 1, false, false, 3};
        game.m_previousObstacles = {removed, before};
        game.m_obstacles = {after, spawned};
        game.m_previousPlayer = game.m_player;
        game.m_previousDistance = game.m_distance;
        game.m_previousVisualLane = game.m_visualLane;

        QImage interpolated(game.size(), QImage::Format_ARGB32_Premultiplied);
        interpolated.fill(Qt::transparent);
        { QPainter painter(&interpolated); game.renderInterpolated(painter, 0.5); }
        const bool restored = game.m_obstacles.size() == 2 &&
            game.m_obstacles[0].rect == after.rect &&
            game.m_obstacles[1].rect == spawned.rect;
        game.m_obstacles[0].rect.moveTop(190.0);
        QImage reference(game.size(), QImage::Format_ARGB32_Premultiplied);
        reference.fill(Qt::transparent);
        { QPainter painter(&reference); game.render(painter); }
        game.m_obstacles = {after, spawned};
        return restored && interpolated == reference;
    }
    static bool missionSceneryAndPainterIsolation(CarRaceGame& game)
    {
        game.m_obstacles.clear();
        game.m_distance = 0.0;
        QImage valley(game.size(), QImage::Format_ARGB32_Premultiplied);
        valley.fill(Qt::transparent);
        {
            QPainter painter(&valley);
            painter.setPen(Qt::magenta);
            const auto pen = painter.pen();
            const auto brush = painter.brush();
            const auto font = painter.font();
            game.render(painter);
            if (painter.pen() != pen || painter.brush() != brush ||
                painter.font() != font) return false;
        }
        game.m_distance = 5000.0;
        QImage mountain(game.size(), QImage::Format_ARGB32_Premultiplied);
        mountain.fill(Qt::transparent);
        { QPainter painter(&mountain); game.render(painter); }
        game.m_distance = 0.0;
        return valley.pixelColor(5, 5) != mountain.pixelColor(5, 5);
    }
    static bool finishScreen(CarRaceGame& game)
    {
        for (const QSize size : {QSize(320, 220), QSize(640, 480), QSize(960, 720)}) {
            game.resize(size);
            game.setLane(1);
            if (game.m_player.bottom() + 12 > size.height() - race::footerHeight(size.height()))
                return false;
        }
        game.m_lives = 1;
        game.m_bestStreak = 4;
        game.loseLife();
        if (game.isRunning()) return false;
        const auto snapshot = [&game]() {
            QImage frame(game.size(), QImage::Format_ARGB32_Premultiplied);
            frame.fill(Qt::transparent);
            game.QWidget::render(&frame);
            return frame;
        };
        const auto result = snapshot();
        game.m_bestStreak = 18;
        if (result == snapshot()) return false;
        game.reset();
        return game.livesRemaining() == 3 && result != snapshot();
    }
    static bool deliverySequence(CarRaceGame& game)
    {
        game.m_distance = 4999.0;
        game.handleInput(50);
        game.update(.02);
        if (game.getScore() != 75 || game.m_cleanDeliveries != 1 ||
            game.m_deliveryTimer <= 0 || game.m_deliveryBonus != 75) return false;
        game.update(.02);
        if (game.getScore() != 75) return false;
        game.loseLife();
        game.m_distance = 9999.0;
        game.handleInput(50);
        game.update(.02);
        if (game.getScore() != 125 || game.m_cleanDeliveries != 1 ||
            game.m_deliveryBonus != 50 || game.m_legDamaged) return false;
        const double remaining = game.m_deliveryTimer;
        game.invalidateSignal();
        game.update(.1);
        if (game.m_deliveryTimer != remaining) return false;
        game.reset();
        return game.m_deliveryTimer == 0 && game.m_deliveryBonus == 0 &&
               game.m_cleanDeliveries == 0 && game.m_bestStreak == 0 &&
               !game.m_legDamaged && game.getScore() == 0;
    }
    static bool uniqueTrafficIdsAcrossCompaction(CarRaceGame& game)
    {
        game.m_obstacles.clear();
        game.m_spawnCount = 0;
        for (int i = 0; i < 6; ++i) game.spawnObstacle();
        if (game.m_obstacles.size() != 6) return false;
        for (int i = 0; i < 6; ++i)
            if (game.m_obstacles[i].id != i + 1) return false;
        game.m_obstacles.erase(game.m_obstacles.begin() + 1);
        game.spawnObstacle();
        if (game.m_obstacles.back().id != 7 || game.m_obstacles.size() != 6)
            return false;
        game.reset();
        game.spawnObstacle();
        return game.m_obstacles.size() == 1 &&
            game.m_obstacles.front().id == 1 && game.m_spawnCount == 1;
    }
    static void advance(CarRaceGame& game, double deltaTime) { game.update(deltaTime); }
    static double distance(const CarRaceGame& game) { return game.m_distance; }
    static bool cancelLongBoost(CarRaceGame& game) {
        game.m_boostCooldown = game.m_boostTimer = 0;
        game.handleTimedInput(50,100000000ULL);
        game.handleTimedInput(98,200000000ULL);
        if (!game.m_boostGestureActive) return false;
        game.invalidateSignal();
        game.handleTimedInput(98,300000000ULL);
        if (game.m_boostGestureActive || !game.m_boostNeedsRelease) return false;
        game.handleTimedInput(50,700000000ULL);
        if (game.boostActive() || game.m_boostNeedsRelease) return false;
        game.handleTimedInput(98,1000000000ULL);
        for (int i=1;i<=7;++i) game.handleTimedInput(98,1000000000ULL+i*200000000ULL);
        if (game.m_boostGestureActive || !game.m_boostNeedsRelease || game.boostActive()) return false;
        game.handleTimedInput(50,2500000000ULL);
        game.handleTimedInput(98,2600000000ULL);
        game.handleTimedInput(98,2800000000ULL);
        game.handleTimedInput(50,3000000000ULL);
        return game.boostActive() && !game.m_boostGestureActive;
    }
    static bool trafficWarning(CarRaceGame& game) {
        game.m_obstacles.clear();
        game.m_roadSpeed = 200;
        game.m_collisionTimer = 0;
        auto rect = game.m_player;
        rect.moveBottom(game.m_player.top()-80);
        game.m_obstacles.push_back({rect, game.m_lane, false, true, 1});
        game.m_obstacles.push_back({rect.translated(160,0), 2, false, false, 2});
        if (game.trafficSecondsAhead() >= 0) return false;
        game.m_obstacles.push_back({rect, game.m_lane, false, false, 3});
        if (std::abs(game.trafficSecondsAhead()-0.4) > 1e-6) return false;
        game.m_collisionTimer = 0.5;
        return game.trafficSecondsAhead() < 0;
    }
    static bool protectedContact(CarRaceGame& game) {
        game.m_collisionTimer = .05;
        game.m_passStreak = 2;
        game.m_obstacles.push_back({game.m_player, game.m_lane, false, false, 1});
        const int score = game.getScore(), lives = game.m_lives;
        game.handleInput(50);
        game.update(.01);
        game.update(.06);
        return game.m_obstacles.empty() && game.m_lives == lives &&
               game.getScore() == score && game.m_passStreak == 2;
    }
    static bool boostedDistance(CarRaceGame& game) {
        game.m_distance=0.0; game.m_scoreDistanceAccumulator=0.0;
        game.m_boostTimer=1.0; game.update(0.1);
        return std::abs(game.m_distance-170.0*1.35*0.1)<1e-8 &&
               std::abs(game.m_scoreDistanceAccumulator-game.m_distance)<1e-8;
    }
};

struct ReactionForceGameTestAccess
{
    static void prepareGo(ReactionForceGame& game, double reactionSeconds)
    {
        game.m_hasSensorSample = true;
        game.m_inputAge = 0.0;
        game.m_inputClock.start();
        game.m_awaitingNeutral = false;
        game.m_phase = ReactionForceGame::Go;
        game.m_phaseTime = reactionSeconds;
        game.m_pulseActive = false;
        game.m_pulseElapsed = 0.0;
    }

    static void completePulse(ReactionForceGame& game, double duration)
    {
        game.m_pulseElapsed = duration;
        game.m_inputAge = 0.0;
        game.handleInput(0.0);
    }

    static void hold(ReactionForceGame& game) {
        for (int i=0; i<12; ++i) {
            game.handleSensorInput(80.0);
            game.update(0.1);
        }
    }

    static void expireSignal(ReactionForceGame& game)
    {
        // Stall the actual clock without pumping any simulated frames.
        game.m_inputClock.start();
        QThread::msleep(400);
        game.m_awaitingNeutral = false;
        game.m_phase = ReactionForceGame::Go;
        game.update(0.01);
    }

    static void renderAt(ReactionForceGame& game, int width, int height)
    {
        game.resize(width, height);
        QImage image(width, height, QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::transparent);
        QPainter painter(&image);
        game.render(painter);
        painter.end();
    }
};


} // namespace games

#define REQUIRE(condition) do { \
    if (!(condition)) { \
        std::fprintf(stderr, "Game factory regression failed at %s:%d: %s\n", __FILE__, __LINE__, #condition); \
        std::abort(); \
    } \
} while (false)

static void waitForEvents(int milliseconds)
{
    QEventLoop loop;
    QTimer::singleShot(milliseconds, &loop, &QEventLoop::quit);
    loop.exec();
}

static bool waitForCondition(const std::function<bool()>& condition, int timeoutMilliseconds)
{
    QElapsedTimer elapsed;
    elapsed.start();
    while (!condition() && elapsed.elapsed() < timeoutMilliseconds)
        waitForEvents(20);
    return condition();
}

namespace games {
struct MemoryForceGameTestAccess {
    static void tick(MemoryForceGame& game, double force, int count) {
        for (int i = 0; i < count; ++i) {
            game.handleSensorInput(force);
            game.update(0.02);
        }
    }
    static void expire(MemoryForceGame& game) {
        game.m_inputClock.invalidate();
        game.update(0.02);
    }
    static void pulse(MemoryForceGame& game, int code) {
        tick(game, 32.0 + 20.0 * (code/2), code%2 ? 40 : 12);
        tick(game, 0.0, 1);
    }
};
struct SubmarinePilotGameTestAccess {
    static void tick(SubmarinePilotGame& game, double force, int count) {
        for (int i = 0; i < count; ++i) {
            game.handleSensorInput(force);
            game.update(0.02);
        }
    }
    static void expire(SubmarinePilotGame& game) {
        game.m_inputClock.invalidate();
        game.update(0.02);
    }
};
struct SpaceDockingGameTestAccess {
    static void tick(SpaceDockingGame& game, double force, int count) {
        for (int i = 0; i < count; ++i) {
            game.handleSensorInput(force);
            game.update(0.02);
        }
    }
    static void expire(SpaceDockingGame& game) {
        game.m_inputClock.invalidate();
        game.update(0.02);
    }
};
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    for (int i = -100; i <= 100; ++i) {
        const double current = i / 100.0;
        const double trim = games::controlGuide::trimForce(current);
        REQUIRE(std::abs(0.30*(trim-50)/32 + 0.08*current) < 1e-10);
        for (double nominal : {20.0, 50.0, 80.0}) {
            const double force = games::controlGuide::depthForce(nominal,current,0.008);
            REQUIRE(std::abs(0.008*(force-nominal)+0.07*current) < 1e-10);
        }
    }
    for (int port=0; port<5; ++port) {
        const double speed = 0.12-0.008*port;
        const int limit = games::controlGuide::approachLimit(speed,18,85);
        REQUIRE(0.30*(limit-18)/67 <= speed);
        REQUIRE(0.30*(limit+1-18)/67 > speed);
    }

    const auto crystalFrame = [](double angle) {
        QImage image(64,64,QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::transparent);
        QPainter painter(&image);
        games::art::crystal(painter,QPointF(32,32),24,angle,QColor(255,168,28));
        painter.end();
        return image;
    };
    {
        using games::PulseCue;
        const auto cue = [](double seconds, double peak) {
            return games::pulseCue(seconds, 0.07, 0.60, peak, 40, 60);
        };
        REQUIRE(cue(0.06,50) == PulseCue::Hold);
        REQUIRE(cue(0.07,40) == PulseCue::Release);
        REQUIRE(cue(0.60,60) == PulseCue::Release);
        REQUIRE(cue(0.601,50) == PulseCue::TooLong);
        REQUIRE(cue(0.10,39) == PulseCue::Increase);
        REQUIRE(cue(0.10,61) == PulseCue::TooStrong);
        REQUIRE(games::holdMilliseconds(0.0595,0.06) == 1);
        REQUIRE(games::holdMilliseconds(0.06,0.06) == 0);
    }
    const auto gem = crystalFrame(15);
    REQUIRE(qAlpha(gem.pixel(32,32)) > 0);
    REQUIRE(qAlpha(gem.pixel(0,0)) == 0);
    REQUIRE(gem != crystalFrame(55));

    // Check the real paint output before and after a cache hit and eviction.
    {
        const QColor top(7, 19, 38), bottom(40, 88, 140);
        const auto frame = [&](int reduction) {
            QImage image(96, 96, QImage::Format_ARGB32_Premultiplied);
            image.fill(Qt::transparent);
            QPainter p(&image);
            games::art::sky(p, image.rect(), top, bottom, reduction);
            if (!reduction)
                games::art::glow(p, QPointF(48, 48), 24, QColor(120, 239, 255, 220));
            p.end();
            return image;
        };
        const QImage cold = frame(0);
        const QImage warm = frame(0);
        QPixmapCache::clear();
        if (cold != warm || cold != frame(0) ||
            cold.pixelColor(4, 4) == cold.pixelColor(4, 90) ||
            cold.pixelColor(48, 48).green() <= frame(1).pixelColor(48, 48).green() ||
            frame(2).pixelColor(4, 90) != top) {
            qCritical("Arcade texture rendering failed");
            return EXIT_FAILURE;
        }
    }

    const QStringList ids = {
        QStringLiteral("sin_game"),
        QStringLiteral("tan_game"),
        QStringLiteral("kotangens"),
        QStringLiteral("trapez"),
        QStringLiteral("funkcje_mieszane"),
        QStringLiteral("pong"),
        QStringLiteral("arkanoid"),
        QStringLiteral("flappy_bird"),
        QStringLiteral("mario"),
        QStringLiteral("galaga"),
        QStringLiteral("archer"),
        QStringLiteral("car_race"),
        QStringLiteral("scorched_earth"),
        QStringLiteral("precision_crane"),
        QStringLiteral("rhythm_force"),
        QStringLiteral("force_maze"),
        QStringLiteral("balance_tower"),
        QStringLiteral("reaction_force"),
        QStringLiteral("space_docking"),
        QStringLiteral("submarine_pilot"),
        QStringLiteral("memory_force")
    };

    // Opt-in smoke test for the actual game widgets on a graphical desktop.
    // Run once with BIOFEEDBACK_TEST_SCENES=raster and again with =gl.
    const auto sceneMode = qgetenv("BIOFEEDBACK_TEST_SCENES");
    if (sceneMode == "gl" || sceneMode == "raster") {
        const bool gl = sceneMode == "gl";
        qputenv("BIOFEEDBACK_GAME_GL", gl ? "1" : "0");
        int failures = 0;
        for (const auto& id : ids) {

            if (qgetenv("BIOFEEDBACK_BENCH_SPRITES") == "1" &&
                id != QStringLiteral("mario") && id != QStringLiteral("car_race")) continue;
            if (qgetenv("BIOFEEDBACK_BENCH_MARIO") == "1" && id != QStringLiteral("mario"))
                continue;
            std::unique_ptr<games::GameEngine> scene(games::createGame(id));
            REQUIRE(scene != nullptr);
            const int w = qEnvironmentVariableIntValue("BIOFEEDBACK_BENCH_WIDTH");
            const int h = qEnvironmentVariableIntValue("BIOFEEDBACK_BENCH_HEIGHT");
            scene->resize(w > 0 ? w : 960, h > 0 ? h : 540);
            scene->show();
            scene->start();
            const bool ready = waitForCondition([&]() {
                const auto stats = scene->getGameStats();
                if (!gl)
                    return stats.contains(QStringLiteral("paint_engine=raster;")) &&
                           stats.contains(QStringLiteral("gl_state=disabled;"));
                return stats.contains(QStringLiteral("paint_engine=opengl;")) &&
                       stats.contains(QStringLiteral("gl_state=active;")) &&
                       stats.contains(QStringLiteral("gl_swaps=")) &&
                       !stats.contains(QStringLiteral("gl_swaps=0;"));
            }, 2000);
            std::fprintf(stderr, "%s %s %s\n", ready ? "PASS" : "FAIL",
                         qPrintable(id), qPrintable(scene->getGameStats()));
            if (!ready) ++failures;
            if (ready && qgetenv("BIOFEEDBACK_BENCH") == "1") {
                const bool live = qgetenv("BIOFEEDBACK_BENCH_LIVE") == "1";
                if (!live) scene->pause();
                QWidget* target = gl
                    ? scene->findChild<QWidget*>(QStringLiteral("biofeedbackGlScene"))
                    : static_cast<QWidget*>(scene.get());
                REQUIRE(target && target->isVisible());
                QPointer<QWidget> surface(target);
                QTimer pump;
                pump.setTimerType(Qt::PreciseTimer);
                QObject::connect(&pump, &QTimer::timeout, &pump, [surface]() {
                    if (surface) surface->update();
                });
                int sampleIndex = 0;
                QTimer replay;
                replay.setTimerType(Qt::PreciseTimer);
                QObject::connect(&replay, &QTimer::timeout, &replay, [&]() {
                    // Repeating synthetic force ramp with a neutral interval.
                    const int phase = sampleIndex++ % 80;
                    scene->handleSensorInput(phase < 10 ? 0.0 :
                        (phase < 45 ? phase - 10 : 80 - phase) * 2.0);
                });
                if (live) replay.start(10);
                else pump.start(16);
                waitForEvents(300);
                const auto field = [](const QString& stats, const QString& name) -> qint64 {
                    for (const auto& part : stats.split(QStringLiteral("; "))) {
                        if (part.startsWith(name + QStringLiteral("="))) {
                            bool ok = false;
                            const auto value = part.mid(name.size() + 1).toLongLong(&ok);
                            REQUIRE(ok);
                            return value;
                        }
                    }
                    REQUIRE(false);
                    return -1;
                };
                const auto before = scene->getGameStats();
                QElapsedTimer wall;
                wall.start();
                const auto cpu = std::clock();
                waitForEvents(1500);
                const auto endCpu = std::clock();
                const auto ns = wall.nsecsElapsed();
                pump.stop();
                replay.stop();
                const auto after = scene->getGameStats();
                const auto delta = [&](const QString& name) {
                    return field(after, name) - field(before, name);
                };
                const auto frames = delta(QStringLiteral("render_frames"));
                const auto swaps = delta(QStringLiteral("gl_swaps"));
                REQUIRE(cpu != std::clock_t(-1) && endCpu >= cpu && frames > 0 && ns > 0);
                REQUIRE(surface && (live || scene->isPaused()));
                const bool ended = live && !scene->isRunning();
                REQUIRE(!gl || (swaps > 0 && (after.contains(QStringLiteral("gl_state=active;")) ||
                    (ended && after.contains(QStringLiteral("gl_state=ready;"))))));
                QJsonObject row;
                row.insert(QStringLiteral("game"), id);
                row.insert(QStringLiteral("canonical"), games::canonicalGameId(id));
                row.insert(QStringLiteral("width"), scene->width());
                row.insert(QStringLiteral("height"), scene->height());
                row.insert(QStringLiteral("dpr"), scene->devicePixelRatioF());
                row.insert(QStringLiteral("qt"), QString::fromLatin1(qVersion()));
                row.insert(QStringLiteral("platform"), QGuiApplication::platformName());
                row.insert(QStringLiteral("mode"), QString::fromLatin1(sceneMode));
                const auto steps = delta(QStringLiteral("simulation_steps"));
                row.insert(QStringLiteral("live"), live);
                row.insert(QStringLiteral("finished_early"), live && !scene->isRunning());
                row.insert(QStringLiteral("steps"), double(steps));
                row.insert(QStringLiteral("step_us"), steps > 0 ?
                    delta(QStringLiteral("simulation_total_ns")) / 1000.0 / steps : 0.0);
                row.insert(QStringLiteral("clamped_ms"), double(delta(QStringLiteral("clamped_ms"))));
                row.insert(QStringLiteral("backdrop_hits"), double(delta(QStringLiteral("backdrop_hits"))));
                row.insert(QStringLiteral("hud_hits"), double(delta(QStringLiteral("hud_hits"))));
#if defined(__aarch64__) && defined(__ARM_NEON) && (defined(__GNUC__) || defined(__clang__))
                row.insert(QStringLiteral("neon_build"), true);
#else
                row.insert(QStringLiteral("neon_build"), false);
#endif
                row.insert(QStringLiteral("paint_hz"), frames * 1e9 / ns);
                row.insert(QStringLiteral("swap_hz"), swaps * 1e9 / ns);
                row.insert(QStringLiteral("cpu_us_per_paint"), (endCpu - cpu) * 1e6 / CLOCKS_PER_SEC / frames);
                row.insert(QStringLiteral("draw_us"), delta(QStringLiteral("render_total_ns")) / 1000.0 / frames);
                row.insert(QStringLiteral("renderer"), after.section(QStringLiteral("gl_renderer="), -1));
                std::fprintf(stdout, "BENCH %s\n", QJsonDocument(row).toJson(QJsonDocument::Compact).constData());
                std::fflush(stdout);
            }
            scene->stop();
        }
        return failures == 0 ? 0 : 1;
    }

    // Every visible catalog entry and every historical alias must construct
    // the same game type; aliases are unique after canonicalization.
    QSet<QString> catalogIds;
    QSet<QString> allAliases;
    for (const auto& entry : games::gameCatalog()) {
        REQUIRE(!entry.id.isEmpty() && !entry.label.isEmpty());
        REQUIRE(!catalogIds.contains(entry.id) && !allAliases.contains(entry.id));
        catalogIds.insert(entry.id);
        allAliases.insert(entry.id);
        std::unique_ptr<games::GameEngine> canonical(games::createGame(entry.id));
        REQUIRE(canonical != nullptr);
        const auto* mission = games::missionFor(entry.id);
        REQUIRE(mission != nullptr);
        REQUIRE(mission->rank(0) == 0 && mission->goal(0) == mission->points);
        REQUIRE(mission->rank(mission->points) == 1);
        REQUIRE(mission->rank(mission->points*3) == 2);
        REQUIRE(mission->rank(mission->points*6) == 3);
        canonical->resize(640,480);
        canonical->start();
        const auto* story = games::storyFor(entry.id);
        REQUIRE(story != nullptr);
        games::StoryRun run;
        for (int level=0; level<3; ++level) {
            const auto* course = games::courseFor(mission->id);
            REQUIRE(course != nullptr);
            games::LiveHazard live{course,level};
            REQUIRE(course->warning[0]);
            int warnings = 0;
            double maximum = 0;
            for (int step=0; step<120*(10-level); ++step) {
                if (live.tick(1.0/120)) ++warnings;
                REQUIRE((live.tenthsLeft() > 0) == live.visible());
                REQUIRE(live.tenthsLeft() <= (live.time < 4 ? 10 : 30));
                REQUIRE(live.power() >= 0 && live.power() <= 1);
                if (step < 470 || step > 850) REQUIRE(live.power() == 0);
                maximum = std::max(maximum,live.power());
            }
            REQUIRE(warnings == 1 && maximum > 0.4);
            const double beforePreview = live.time;
            for (int i=0; i<=24; ++i) {
                auto sample = live;
                sample.time = 4.0 + i/8.0;
                REQUIRE(live.previewPower(i/24.0) == sample.power());
            }
            REQUIRE(live.time == beforePreview);
            REQUIRE(!live.visible());
            REQUIRE(course->stages[level] != course->stages[(level+1)%3]);
            // A short overshoot pauses the hold. A large one cancels it.
            games::StageObstacle jitter{course,level};
            for (int ms : {0, 40, 60, 100, 110, 120}) {
                const auto t = 1000000000ULL + ms*1000000ULL;
                const double excess = ms==60 ? jitter.radius()+1 :
                                      ms==120 ? jitter.radius()+3 : 0;
                REQUIRE(!jitter.feed(jitter.target(t)+excess,t));
                const int expected = ms==0 || ms==120 ? 0 : ms==110 ? 50 : 40;
                REQUIRE(jitter.held == expected*1000000ULL);
                REQUIRE(jitter.recoveryMs() == (ms==60 ? 100 : 0));
            }
            games::StageObstacle model{course,level};
            canonical->prepareObstacle(entry.id,level);
            REQUIRE(canonical->obstacleActive());
            quint64 now = 1000000000ULL;
            auto sample = [&](double value, quint64 dt) {
                now += dt;
                model.feed(value,now);
                canonical->handleTimedInput(value,now);
            };
            for (int i=0; i<80 && !model.passed; ++i)
                sample(model.target(now+12500000),12500000);
            REQUIRE(model.passed == 1);
            if (model.trial() == games::Trial::Mine) {
                sample(model.hazard(),12500000);
                REQUIRE(model.passed == 0);
            }
            const bool lostProgress = model.passed != 0;
            sample(100,250000000);
            REQUIRE(model.signalResetVisible() == lostProgress);
            REQUIRE(model.passed == 0);
            QImage obstacle(640,480,QImage::Format_ARGB32_Premultiplied);
            obstacle.fill(Qt::transparent);
            canonical->QWidget::render(&obstacle);
            REQUIRE(obstacle.pixelColor(320,240).alpha() == 255);
            bool pausedOnce = false;
            for (int i=0; i<400 && !model.done(); ++i) {
                REQUIRE(model.lowerPercent() >= 0 && model.upperPercent() <= 100);
                if (!pausedOnce && model.passed == 1 && model.held) {
                    const double target = model.target(now);
                    canonical->pause();
                    model.pause();
                    canonical->handleTimedInput(100,now+500000000ULL);
                    canonical->resume();
                    sample(target,3000000000ULL);
                    REQUIRE(model.passed == 1 && model.held == 0);
                    REQUIRE(model.target(now) == target);
                    pausedOnce = true;
                }
                REQUIRE(canonical->obstacleActive());
                sample(model.target(now+12500000),12500000);
            }
            REQUIRE(pausedOnce && model.done() && !canonical->obstacleActive());
            REQUIRE(canonical->getScore() == 0);
            REQUIRE(run.stage == level);
            REQUIRE(!run.advance(*mission,-10));
            REQUIRE(!run.advance(*mission,run.goal(*mission)-1));
            REQUIRE(run.advance(*mission,1));
            REQUIRE(run.progress == 0);
        }
        REQUIRE(run.stage == 3 && !run.advance(*mission,5000));
        canonical->showPrologue(entry.id, 0);
        REQUIRE(canonical->showingPrologue());
        canonical->handleTimedInput(90,500000000ULL);
        QImage intro(640,480,QImage::Format_ARGB32_Premultiplied);
        intro.fill(Qt::transparent);
        canonical->QWidget::render(&intro);
        REQUIRE(intro.pixelColor(320,210).alpha() == 255);
        canonical->startLesson(entry.id);
        REQUIRE(!canonical->showingPrologue());
        REQUIRE(canonical->inLesson());
        QImage guide(640,480,QImage::Format_ARGB32_Premultiplied);
        guide.fill(Qt::transparent);
        canonical->QWidget::render(&guide);
        REQUIRE(guide.pixelColor(320,250).alpha() == 255);
        quint64 sampleTime = 1000000000ULL;
        const auto feed = [&](int force, int count) {
            for (int i=0; i<count; ++i) {
                canonical->handleTimedInput(force,sampleTime);
                sampleTime += 20000000ULL;
            }
        };
        const int neutral = (mission->restLow+mission->restHigh)/2;
        feed(neutral,10);
        feed(100,15);
        REQUIRE(canonical->inLesson());
        feed((mission->low+mission->high)/2,40);
        REQUIRE(canonical->inLesson());
        feed(neutral,10);
        REQUIRE(!canonical->inLesson() && canonical->isRunning());
        REQUIRE(canonical->getScore() == 0);
        canonical->stop();
        for (const QString& alias : entry.aliases) {
            REQUIRE(!allAliases.contains(alias));
            allAliases.insert(alias);
            REQUIRE(games::canonicalGameId(alias) == entry.id);
            std::unique_ptr<games::GameEngine> old(games::createGame(alias));
            REQUIRE(old != nullptr && old->gameName() == canonical->gameName());
        }
    }
    REQUIRE(catalogIds.size() == ids.size());
    games::Rehearsal gap;
    gap.mission = games::missionFor(QStringLiteral("pong"));
    REQUIRE(!gap.feed(0, 1000000000ULL));
    REQUIRE(!gap.feed(0, 1300000000ULL));
    REQUIRE(!gap.feed(0, 1100000000ULL));
    REQUIRE(gap.feed(0, 1480000000ULL));
    REQUIRE(gap.step == 1);
    for (const auto& entry : games::gameCatalog()) {
        games::Rehearsal lesson;
        lesson.mission = games::missionFor(entry.id);
        lesson.step = 1;
        const int low = lesson.low();
        REQUIRE(!lesson.feed(low, 1000000000ULL));
        REQUIRE(!lesson.feed(low, 1050000000ULL));
        const double saved = lesson.fraction;
        REQUIRE(saved > 0 && !lesson.feed(low-2, 1090000000ULL));
        REQUIRE(!lesson.feed(low, 1170000000ULL) && lesson.fraction == saved);
        REQUIRE(!lesson.feed(low-2, 1210000000ULL));
        REQUIRE(!lesson.feed(low, 1300000000ULL) && lesson.fraction == 0);
        REQUIRE(!lesson.feed(low, 1350000000ULL) && lesson.fraction > 0);
        REQUIRE(!lesson.feed(low-3, 1360000000ULL) && lesson.fraction == 0);
    }
    for (const auto& id : ids) REQUIRE(catalogIds.contains(games::canonicalGameId(id)));
    REQUIRE(games::canonicalGameId(QStringLiteral("  SIN_GAME  ")) == QStringLiteral("sin"));
    REQUIRE(games::canonicalGameId(QStringLiteral("unknown-game")).isEmpty());

    {
        const auto oldProfile = qgetenv("BIOFEEDBACK_GRAPHICS_PROFILE");
        const auto oldFps = qgetenv("BIOFEEDBACK_GAME_FPS");
        qunsetenv("BIOFEEDBACK_GAME_FPS");
        const char* names[] = {"quality", "balanced", "performance"};
        const int fps[] = {120, 60, 30};
        for (int level = 0; level < 3; ++level) {
            qputenv("BIOFEEDBACK_GRAPHICS_PROFILE", names[level]);
            games::ArcherGame scene;
            scene.reset();
            const auto stats = scene.getGameStats();
            REQUIRE(stats.contains(QStringLiteral("graphics_reduction=%1;").arg(level)));
            REQUIRE(stats.contains(QStringLiteral("effective_fps=%1;").arg(fps[level])));
        }
        if (oldProfile.isNull()) qunsetenv("BIOFEEDBACK_GRAPHICS_PROFILE");
        else qputenv("BIOFEEDBACK_GRAPHICS_PROFILE", oldProfile);
        if (oldFps.isNull()) qunsetenv("BIOFEEDBACK_GAME_FPS");
        else qputenv("BIOFEEDBACK_GAME_FPS", oldFps);
    }

    // Space Docking: real public force input controls only the active axis.
    {
        using Dock = games::SpaceDockingGame;
        using Step = games::SpaceDockingGameTestAccess;
        std::unique_ptr<games::GameEngine> base(games::createGame(QStringLiteral("space-docking")));
        auto* dock = dynamic_cast<Dock*>(base.get());
        REQUIRE(dock != nullptr);
        dock->resize(640, 480);
        dock->start();
        const double initialDistance = dock->distance(), initialOffset = dock->offset();
        Step::tick(*dock, 75.0, 25); // first high input cannot arm
        REQUIRE(!dock->hasFreshSignal() && dock->offset() == initialOffset);
        Step::tick(*dock, 0.0, 1);
        REQUIRE(dock->hasFreshSignal());
        // Slow release and a second squeeze must both cancel the gesture.
        Step::tick(*dock, 90.0, 40);
        Step::tick(*dock, 50.0, 15);
        Step::tick(*dock, 0.0, 1);
        REQUIRE(dock->activeAxis() == Dock::Axis::Alignment);
        Step::tick(*dock, 90.0, 40);
        Step::tick(*dock, 50.0, 1);
        Step::tick(*dock, 90.0, 1);
        Step::tick(*dock, 0.0, 1);
        REQUIRE(dock->activeAxis() == Dock::Axis::Alignment);
        Step::tick(*dock, 75.0, 50);
        Step::tick(*dock, 0.0, 40);
        REQUIRE(std::abs(dock->offset()) < 0.04);
        REQUIRE(dock->distance() == initialDistance);
        Step::tick(*dock, 90.0, 10); // short impulse must not switch
        Step::tick(*dock, 0.0, 1);
        REQUIRE(dock->activeAxis() == Dock::Axis::Alignment);
        Step::tick(*dock, 90.0, 40);
        Step::tick(*dock, 70.0, 3);
        Step::tick(*dock, 40.0, 3);
        Step::tick(*dock, 0.0, 1);
        REQUIRE(dock->activeAxis() == Dock::Axis::Approach);
        Step::tick(*dock, 39.0, 100);
        REQUIRE(dock->distance() < initialDistance && dock->approachSpeed() > 0);
        Step::expire(*dock);
        const double frozenDistance = dock->distance();
        Step::tick(*dock, 90.0, 40);
        REQUIRE(!dock->hasFreshSignal() && dock->distance() == frozenDistance);
        REQUIRE(dock->activeAxis() == Dock::Axis::Approach);
        Step::tick(*dock, 0.0, 1);
        Step::tick(*dock, 39.0, 550);
        REQUIRE(dock->docked() == 1 && dock->lives() == 3 && dock->getScore() >= 100);
        REQUIRE(dock->activeAxis() == Dock::Axis::Alignment && !dock->hasFreshSignal());
        dock->reset();
        REQUIRE(dock->docked() == 0 && dock->lives() == 3 && dock->getScore() == 0);
        dock->stop();
        dock->start();
        Step::tick(*dock, 0.0, 1);
        Step::tick(*dock, 90.0, 40);
        Step::tick(*dock, 0.0, 1);
        Step::tick(*dock, 80.0, 250); // fast, unaligned approach
        REQUIRE(dock->docked() == 0 && dock->lives() == 2 && dock->getScore() == 0);
        dock->stop();
    }

    // Submarine: exercise the full route through the public force path,
    // verify neutral arming, stale freeze, collision and reset.
    {
        using Sub = games::SubmarinePilotGame;
        using Step = games::SubmarinePilotGameTestAccess;
        std::unique_ptr<games::GameEngine> base(games::createGame(QStringLiteral("submarine-pilot")));
        auto* sub = dynamic_cast<Sub*>(base.get());
        REQUIRE(sub != nullptr);
        sub->resize(640, 480);
        sub->start();
        Step::tick(*sub, 50.0, 40);
        REQUIRE(!sub->hasFreshSignal() && sub->progress() == 0.0);
        Step::tick(*sub, 0.0, 1);
        Step::tick(*sub, 50.0, 20);
        REQUIRE(sub->hasFreshSignal() && sub->progress() > 0.0);
        Step::expire(*sub);
        const double frozenProgress = sub->progress(), frozenDepth = sub->depth();
        Step::tick(*sub, 100.0, 40);
        REQUIRE(sub->progress() == frozenProgress && sub->depth() == frozenDepth);
        REQUIRE(!sub->hasFreshSignal());
        Step::tick(*sub, 0.0, 1);
        for (int gate = 0; gate < 15; ++gate) {
            const double force = qRound(sub->nextGateForce());
            REQUIRE(std::abs(0.10 + force * 0.008 - sub->nextGateDepth()) < 0.005);
            for (int i = 0; i < 500 && sub->passedGates() == gate; ++i)
                Step::tick(*sub, force, 1);
            REQUIRE(sub->passedGates() == gate+1 && sub->lives() == 3);
            REQUIRE(sub->treasures() == gate+1);
        }
        REQUIRE(!sub->isRunning() && sub->getScore() == 2250);
        sub->start();
        REQUIRE(sub->passedGates() == 0 && sub->treasures() == 0 && sub->getScore() == 0);
        Step::tick(*sub, 0.0, 1);
        Step::tick(*sub, 100.0, 200);
        REQUIRE(sub->passedGates() == 1 && sub->lives() == 2);
        REQUIRE(sub->getScore() == 0 && !sub->hasFreshSignal());
        sub->reset();
        REQUIRE(sub->passedGates() == 0 && sub->lives() == 3 && sub->progress() == 0.0);
        sub->stop();
    }

    // Memory Force: test the entire five-round sequence with public input,
    // missed/ambiguous impulses and reconnect without a stale partial action.
    {
        using Memory = games::MemoryForceGame;
        using Step = games::MemoryForceGameTestAccess;
        std::unique_ptr<games::GameEngine> base(games::createGame(QStringLiteral("memory-force")));
        auto* memory = dynamic_cast<Memory*>(base.get());
        REQUIRE(memory != nullptr);
        memory->resize(640, 480);
        memory->start();
        // A non-neutral initial sample cannot start a round; only a neutral
        // sample is allowed to arm the preview after a new session.
        Step::tick(*memory, 70.0, 50);
        REQUIRE(memory->phase() == Memory::Phase::AwaitNeutral);
        Step::tick(*memory, 0.0, 150);
        REQUIRE(memory->phase() == Memory::Phase::Recall);
        Step::tick(*memory, 32.0, 6);
        Step::expire(*memory);
        Step::tick(*memory, 32.0, 50);
        REQUIRE(memory->phase() == Memory::Phase::AwaitNeutral && memory->lives() == 3);
        REQUIRE(memory->recalled() == 0 && memory->getScore() == 0);
        // Regression: the first neutral sample after the timeout arms a fresh
        // preview instead of being invalidated on every update.
        Step::tick(*memory, 0.0, 1);
        REQUIRE(memory->phase() == Memory::Phase::Preview);
        Step::tick(*memory, 0.0, 149);
        Step::tick(*memory, 42.0, 12); // ambiguous band
        Step::tick(*memory, 0.0, 1);
        REQUIRE(memory->lives() == 2 && memory->recalled() == 0 && memory->getScore() == 0);
        memory->stop();
        memory->start();
        const int codes[5][6] = {{0,3},{2,5,1},{4,1,3,2},{1,4,2,5,0},{3,0,5,2,1,4}};
        for (int round = 0; round < 5; ++round) {
            Step::tick(*memory, 0.0, 350);
            REQUIRE(memory->round() == round && memory->phase() == Memory::Phase::Recall);
            for (int i = 0; i < round+2; ++i) Step::pulse(*memory,codes[round][i]);
        }
        REQUIRE(!memory->isRunning() && memory->phase() == Memory::Phase::Completed);
        REQUIRE(memory->getScore() == 2000 && memory->lives() == 3);
        memory->start();
        Step::tick(*memory, 0.0, 150);
        Step::tick(*memory, 32.0, 80); // too long: once, not repeated while held
        REQUIRE(memory->lives() == 2 && memory->phase() == Memory::Phase::AwaitNeutral);
        memory->reset();
        REQUIRE(memory->round() == 0 && memory->lives() == 3 && memory->getScore() == 0);
        memory->stop();
    }

    // BF-131/136: the same elapsed interval yields the same filter response.
    for (double gain : {0.45,0.65}) {
        REQUIRE(std::abs(games::forceSmoothingGain(gain,games::nominalForceSampleSeconds())-gain)<1e-12);
        const double half=games::forceSmoothingGain(gain,0.05);
        const double full=games::forceSmoothingGain(gain,0.10);
        REQUIRE(std::abs((1.0-(1.0-half)*(1.0-half))-full)<1e-12);
        REQUIRE(games::forceSmoothingGain(gain,0.0)==0.0);
    }
    // BF-127: removing the first entity and appending another must not
    // interpolate the survivor from the removed entity's coordinates.
    struct RenderFixture { quint64 renderId; int x; };
    const QVector<RenderFixture> oldEntities{{1,10},{2,20}};
    const QVector<RenderFixture> newEntities{{2,18},{3,99}};
    REQUIRE(games::previousEntity(oldEntities,newEntities[0])->x==20);
    REQUIRE(games::previousEntity(oldEntities,newEntities[1])==oldEntities.cend());
    REQUIRE(ids.size() == 21);
    for (const QString& id : ids) {
        std::unique_ptr<games::GameEngine> game(games::createGame(id));
        REQUIRE(game != nullptr);
        REQUIRE(!game->gameName().trimmed().isEmpty());
        game->resize(640, 480);
        game->start();
        REQUIRE(game->isRunning());

        // Exercise every registered game at common desktop and HD aspect ratios.
        // Resizing must not stop the session or invalidate the game instance.
        const QSize motionTestSizes[] = {
            QSize(640, 480), QSize(1280, 720),
            QSize(1920, 1080), QSize(2560, 1440), QSize(640, 480)
        };
        for (const QSize& testSize : motionTestSizes) {
            game->resize(testSize);
            waitForEvents(8);
            REQUIRE(game->isRunning());

            // Render actual widget output, not merely resize the hidden widget.
            // Sample the frame at a bounded cost even at 2560x1440. A running
            // arcade widget paints an opaque scene rather than a blank image.
            QImage frame(testSize, QImage::Format_ARGB32_Premultiplied);
            REQUIRE(!frame.isNull());
            frame.fill(Qt::transparent);
            game->QWidget::render(&frame);
            bool opaquePixel = false;
            bool variedPixel = false;
            const QRgb first = frame.pixel(0, 0);
            for (int y = 0; y < frame.height(); y += 16) {
                for (int x = 0; x < frame.width(); x += 16) {
                    const QRgb pixel = frame.pixel(x, y);
                    opaquePixel |= qAlpha(pixel) == 255;
                    variedPixel |= pixel != first;
                }
            }
            if (!opaquePixel || !variedPixel) {
                std::fprintf(stderr, "Empty or uniform game frame: %s (%dx%d)\n",
                             qPrintable(id), testSize.width(), testSize.height());
            }
            REQUIRE(opaquePixel && variedPixel);
        }
        // Render instrumentation must count the explicit offscreen frames.
        const auto stats = game->getGameStats();
        bool rendersOk = false;
        const auto renders = stats.section(QStringLiteral("render_frames="), 1, 1)
            .section(';', 0, 0).toULongLong(&rendersOk);
        REQUIRE(rendersOk && renders >= sizeof(motionTestSizes) / sizeof(motionTestSizes[0]));

        game->handleSensorInput(25.0);
        waitForEvents(35);
        game->pause();
        REQUIRE(game->isPaused());
        game->start();
        REQUIRE(game->isRunning() && !game->isPaused());
        game->stop();
        REQUIRE(!game->isRunning());
    }

    // BF-121/128/129: a real elapsed stall must cancel gestures and freeze Galaga.
    games::MarioGame staleMario;
    {
        const auto gap = games::flightGap(200, 120, 15);
        REQUIRE(gap.contains(155) && gap.contains(245));
        REQUIRE(!gap.contains(154.99) && !gap.contains(245.01));
        REQUIRE(games::flightGap(100,30,15).contains(100));
        REQUIRE(!games::flightGap(100,29,15).contains(100));
        games::GalagaGame batch;
        batch.resize(640,480);
        batch.start();
        batch.handleTimedInput(96,1000000000ULL);
        batch.handleTimedInput(20,1200000000ULL);
        REQUIRE(batch.specialCharges()==2);
        batch.handleTimedInput(96,1300000000ULL);
        batch.handleTimedInput(96,1500000000ULL);
        batch.handleTimedInput(20,1700000000ULL);
        batch.handleTimedInput(20,1710000000ULL);
        REQUIRE(batch.specialCharges()==1);
        REQUIRE(games::GalagaGameTestAccess::emptyPulseKeepsControl(batch));
        batch.stop();
    }
    games::GalagaGame staleGalaga;
    staleMario.resize(640,480); staleGalaga.resize(640,480);
    staleMario.start(); staleGalaga.start();
    staleMario.handleSensorInput(100.0);
    REQUIRE(!staleMario.playerCharging());
    staleMario.handleSensorInput(0.0);
    staleMario.handleSensorInput(100.0); staleGalaga.handleSensorInput(98.0);
    REQUIRE(staleMario.playerCharging());
    const auto galagaClock=games::GalagaGameTestAccess::elapsed(staleGalaga);
    QThread::msleep(400);
    const double frozenScroll = staleMario.worldScrollDistance();
    games::MarioGameTestAccess::step(staleMario);
    staleMario.handleSensorInput(100.0);
    games::MarioGameTestAccess::step(staleMario);
    REQUIRE(staleMario.worldScrollDistance()==frozenScroll && !staleMario.playerCharging());
    staleMario.handleSensorInput(0.0);
    REQUIRE(!staleMario.playerCharging() && staleMario.playerVerticalVelocity()==0.0);
    games::GalagaGameTestAccess::step(staleGalaga);
    REQUIRE(games::GalagaGameTestAccess::elapsed(staleGalaga)==galagaClock);
    staleGalaga.handleSensorInput(20.0);
    REQUIRE(staleGalaga.specialCharges()==2);
    staleMario.stop(); staleGalaga.stop();
    games::GalagaGame disconnectedGalaga;
    disconnectedGalaga.resize(640, 480);
    disconnectedGalaga.start();
    REQUIRE(games::GalagaGameTestAccess::disconnectCancelsGesture(disconnectedGalaga));
    disconnectedGalaga.stop();
    games::GalagaGame resizedGalaga;
    resizedGalaga.resize(640, 480);
    resizedGalaga.start();
    REQUIRE(games::GalagaGameTestAccess::resizeScalesMovingActors(resizedGalaga));
    resizedGalaga.stop();
    games::GalagaGame protectedGalaga;
    protectedGalaga.resize(640, 480);
    protectedGalaga.start();
    REQUIRE(games::GalagaGameTestAccess::protectsAgainstMultipleHits(protectedGalaga));
    protectedGalaga.stop();

    // BF-132/133/138/139: score the detected contact and freeze all motion during signal loss.
    for (const QSize size : {QSize(640,480), QSize(1280,720), QSize(1920,1080), QSize(2560,1440)}) {
        for (int band = 0; band < 3; ++band) {
            games::ArcherGame shot;
            shot.resize(size);
            shot.start();
            REQUIRE(games::ArcherGameTestAccess::fullFlight(shot, band));
            shot.stop();
        }
    }
    {
        games::ForceMazeGame maze;
        using State = games::GameEngine::SessionState;
        REQUIRE(maze.sessionState() == State::Ready);
        maze.start();
        REQUIRE(maze.sessionState() == State::Running);
        maze.pause();
        REQUIRE(maze.sessionState() == State::Paused);
        maze.resume();
        REQUIRE(games::ForceMazeGameTestAccess::contact(maze));
        REQUIRE(games::ForceMazeGameTestAccess::recovery(maze));
        maze.stop();
        REQUIRE(maze.sessionState() == State::Interrupted);
        maze.reset();
        REQUIRE(maze.sessionState() == State::Ready);
    }
    games::ArcherGame staleArcher;
    games::ScorchedEarthGame staleArtillery;
    staleArcher.resize(640,480); staleArtillery.resize(640,480);
    staleArcher.start(); staleArtillery.start();
    staleArcher.handleSensorInput(50.0); staleArtillery.handleSensorInput(40.0);
    const auto archerTarget=games::ArcherGameTestAccess::target(staleArcher);
    const auto artilleryDelay=games::ScorchedEarthGameTestAccess::delay(staleArtillery);
    QThread::msleep(400);
    games::ArcherGameTestAccess::step(staleArcher);
    games::ScorchedEarthGameTestAccess::step(staleArtillery);
    REQUIRE(games::ArcherGameTestAccess::target(staleArcher)==archerTarget);
    REQUIRE(games::ScorchedEarthGameTestAccess::delay(staleArtillery)==artilleryDelay);
    staleArcher.handleSensorInput(50.0); staleArtillery.handleSensorInput(40.0);
    REQUIRE(games::ArcherGameTestAccess::ballisticStep(staleArcher));
    REQUIRE(games::ArcherGameTestAccess::contactScore(staleArcher));
    REQUIRE(games::ArcherGameTestAccess::directionalMiss(staleArcher));
    REQUIRE(games::ArcherGameTestAccess::movingTargetContact(staleArcher));
    REQUIRE(games::ScorchedEarthGameTestAccess::ballisticStep(staleArtillery));
    staleArcher.stop(); staleArtillery.stop();
    games::ArcherGame replacementArcher;
    replacementArcher.resize(640, 480);
    replacementArcher.start();
    REQUIRE(games::ArcherGameTestAccess::replacementDoesNotInterpolateOldArrow(replacementArcher));
    replacementArcher.stop();
    games::ScorchedEarthGame feedbackArtillery;
    feedbackArtillery.resize(640,480);
    feedbackArtillery.start();
    REQUIRE(games::ScorchedEarthGameTestAccess::turnFeedback(feedbackArtillery));
    feedbackArtillery.stop();
    games::ScorchedEarthGame curvedArtillery;
    curvedArtillery.resize(640, 480);
    curvedArtillery.start();
    REQUIRE(games::ScorchedEarthGameTestAccess::detectsCurvedSweepWithZeroChord(curvedArtillery));
    curvedArtillery.stop();

    games::ScorchedEarthGame roundArtillery;
    roundArtillery.resize(640, 480);
    roundArtillery.start();
    REQUIRE(games::ScorchedEarthGameTestAccess::advancesRoundOnce(roundArtillery));
    roundArtillery.stop();
    games::ScorchedEarthGame terminalArtillery;
    terminalArtillery.resize(640, 480);
    terminalArtillery.start();
    REQUIRE(games::ScorchedEarthGameTestAccess::terminalHitClearsBeforeEndSignal(terminalArtillery));

    // BF-111/116/134/137: stall the real clock, not the simulation step.
    games::ArkanoidGame staleArkanoid;
    games::FlappyBirdGame staleFlappy;
    games::CarRaceGame staleCar;
    staleArkanoid.resize(640,480); staleFlappy.resize(640,480); staleCar.resize(640,480);
    staleArkanoid.start(); staleFlappy.start(); staleCar.start();
    staleArkanoid.handleSensorInput(100.0); staleFlappy.handleSensorInput(0.0);
    staleFlappy.handleSensorInput(100.0); staleCar.handleSensorInput(50.0);
    const auto paddleBefore=staleArkanoid.paddlePositionX();
    const auto flappyBefore=staleFlappy.birdVerticalVelocity();
    const auto carBefore=games::CarRaceGameTestAccess::distance(staleCar);
    QThread::msleep(400);
    games::ArkanoidGameTestAccess::step(staleArkanoid,0.1);
    staleFlappy.update(0.1); games::CarRaceGameTestAccess::advance(staleCar,0.1);
    REQUIRE(staleArkanoid.paddlePositionX()==paddleBefore);
    REQUIRE(staleFlappy.birdVerticalVelocity()==flappyBefore);
    REQUIRE(games::CarRaceGameTestAccess::distance(staleCar)==carBefore);
    staleCar.handleSensorInput(50.0);
    REQUIRE(games::CarRaceGameTestAccess::boostedDistance(staleCar));
    REQUIRE(games::CarRaceGameTestAccess::protectedContact(staleCar));
    REQUIRE(games::CarRaceGameTestAccess::trafficWarning(staleCar));
    REQUIRE(games::CarRaceGameTestAccess::cancelLongBoost(staleCar));
    staleArkanoid.stop(); staleFlappy.stop(); staleCar.stop();
    games::PrecisionCraneGame staleCrane;
    staleCrane.resize(640,480); staleCrane.start(); staleCrane.handleSensorInput(90.0);
    games::PrecisionCraneGameTestAccess::step(staleCrane);
    const auto craneClock=games::PrecisionCraneGameTestAccess::obstacleClock(staleCrane);
    QThread::msleep(400);
    REQUIRE(!staleCrane.hasFreshSignal());
    games::PrecisionCraneGameTestAccess::step(staleCrane);
    REQUIRE(games::PrecisionCraneGameTestAccess::obstacleClock(staleCrane)==craneClock);
    REQUIRE(!staleCrane.gestureActive());
    staleCrane.handleSensorInput(0.0);
    games::PrecisionCraneGameTestAccess::step(staleCrane);
    REQUIRE(staleCrane.controlAxis()==games::PrecisionCraneGame::HorizontalAxis);
    staleCrane.stop();

    games::CarRaceGame finishedRace;
    finishedRace.start();
    REQUIRE(games::CarRaceGameTestAccess::finishScreen(finishedRace));

    games::CarRaceGame deliveryRace;
    deliveryRace.resize(640, 480);
    deliveryRace.start();
    REQUIRE(games::CarRaceGameTestAccess::deliverySequence(deliveryRace));
    deliveryRace.stop();

    games::CarRaceGame matchingRace;
    matchingRace.resize(640, 480);
    matchingRace.start();
    REQUIRE(checkCarRaceRules());
    REQUIRE(games::CarRaceGameTestAccess::trafficInterpolationPreservesIdentity(matchingRace));
    REQUIRE(games::CarRaceGameTestAccess::uniqueTrafficIdsAcrossCompaction(matchingRace));
    REQUIRE(games::CarRaceGameTestAccess::missionSceneryAndPainterIsolation(matchingRace));
    matchingRace.stop();

    // BF-112–115: compact geometry, campaign speed, and corrected collisions.
    {
        using namespace games::paddle;
        REQUIRE(serveVelocity(-80,44,100)==80);
        REQUIRE(serveVelocity(80,56,100)==-80);
        REQUIRE(serveVelocity(-80,50,100)==-80);
        REQUIRE(serveVelocity(80,50,100)==80);
        games::LiveHazard drift{games::courseFor("pong"),0};
        REQUIRE(intercept(50,60,1,100,5,drift,0.16)==80);
        drift.time=3.9;
        REQUIRE(intercept(50,0,0.8,100,5,drift,0.16)>50);
        REQUIRE(drift.time==3.9);
        drift.time=5.6;
        REQUIRE(intercept(50,0,0.6,100,5,drift,0.13)<50);
    }
    REQUIRE(games::paddle::rebound(-10,100,5)==20);
    REQUIRE(games::paddle::rebound(110,100,5)==80);
    REQUIRE(games::paddle::rebound(205,100,5)==25);
    games::ArkanoidGame recovery;
    recovery.resize(640,480);
    recovery.start();
    REQUIRE(games::ArkanoidGameTestAccess::recoveryServe(recovery));
    recovery.stop();
    games::ArkanoidGame geometryArkanoid;
    geometryArkanoid.resize(640, 480);
    geometryArkanoid.start();
    games::ArkanoidGameTestAccess::levelUp(geometryArkanoid);
    const double levelSpeed = games::ArkanoidGameTestAccess::speed(geometryArkanoid);
    games::ArkanoidGameTestAccess::resizeGeometry(geometryArkanoid, 20, 100);
    REQUIRE(games::ArkanoidGameTestAccess::paddleFits(geometryArkanoid));
    REQUIRE(games::ArkanoidGameTestAccess::freezesInCompactViewport(geometryArkanoid));
    games::ArkanoidGameTestAccess::resizeGeometry(geometryArkanoid, 640, 480);
    REQUIRE(games::ArkanoidGameTestAccess::paddleFits(geometryArkanoid));
    REQUIRE(games::ArkanoidGameTestAccess::speed(geometryArkanoid) == levelSpeed);
    REQUIRE(games::ArkanoidGameTestAccess::noPhantomBrickAfterPaddleBounce(geometryArkanoid));
    geometryArkanoid.stop();
    games::ArkanoidGame compactStart;
    compactStart.resize(100, 100);
    compactStart.start();
    REQUIRE(games::ArkanoidGameTestAccess::freezesInCompactViewport(compactStart));
    games::ArkanoidGameTestAccess::resizeGeometry(compactStart, 640, 480);
    REQUIRE(games::ArkanoidGameTestAccess::paddleFits(compactStart));
    compactStart.stop();

    // BF-101/103: configured difficulty survives start; missing signal is
    // coverage loss, not an unsuccessful movement observation.
    {
        const auto band = games::track::guide(0.5, 240, 48, 480);
        REQUIRE(band.low == 40 && band.high == 60 && band.direction == 0);
        REQUIRE(games::track::guide(0.39,240,48,480).direction == 1);
        REQUIRE(games::track::guide(0.61,240,48,480).direction == -1);
        REQUIRE(games::track::guide(0.40,240,48,480).direction == 0);
        REQUIRE(games::track::guide(0.60,240,48,480).direction == 0);
        REQUIRE(games::track::guide(1,0,48,480).high == 100);
        REQUIRE(games::track::guide(0,480,48,480).low == 0);
        const auto previous = QStringLiteral("Zwiększ siłę");
        REQUIRE(games::track::prompt(0.5,240,48,480,350,previous).contains(QStringLiteral("Utrzymaj")));
        REQUIRE(games::track::prompt(0.8,240,48,480,350,previous).contains(QStringLiteral("Zmniejsz")));
    }
    games::SinGame configuredSin;
    games::TanGame configuredTan;
    configuredSin.resize(640, 480);
    configuredTan.resize(640, 480);
    configuredSin.setDifficultyLevel(3);
    configuredTan.setDifficultyLevel(4);
    configuredSin.start();
    configuredTan.start();
    REQUIRE(configuredSin.getDifficultyLevel() == 3 && configuredTan.getDifficultyLevel() == 4);
    configuredSin.update(0.1);
    configuredTan.update(0.1);
    configuredSin.handleSensorInput(50.0);
    configuredTan.handleSensorInput(50.0);
    configuredSin.update(0.1);
    configuredTan.update(0.1);
    REQUIRE(std::abs(games::SinGameTestAccess::coverage(configuredSin) - 0.5) < 1e-8);
    REQUIRE(std::abs(games::TanGameTestAccess::coverage(configuredTan) - 0.5) < 1e-8);
    configuredSin.stop();
    configuredTan.stop();
    games::PongGame configuredPong;
    configuredPong.resize(640, 480);
    configuredPong.start();
    REQUIRE(games::PongGameTestAccess::preservesMatchOnDifficultyChange(configuredPong));
    REQUIRE(games::PongGameTestAccess::pauseRequiresFreshSample(configuredPong));
    configuredPong.stop();

    // BF-104/105/107: all mathematical modes remain within the reachable
    // viewport at maximum amplitude and the common setter controls every wave.
    using Track = games::FunctionTrackGame;
    using TrackAccess = games::FunctionTrackGameTestAccess;
    {
        games::SinGame meterSin;
        meterSin.resize(640, 480);
        meterSin.start();
        REQUIRE(games::SinGameTestAccess::hidesStaleForceMeter(meterSin));
        REQUIRE(games::SinGameTestAccess::pauseRequiresNewSample(meterSin));
        REQUIRE(games::SinGameTestAccess::configurationSynchronizesGeometry(meterSin));
        meterSin.stop();
        games::TanGame gateTan;
        gateTan.resize(640, 480);
        gateTan.start();
        REQUIRE(games::TanGameTestAccess::hidesStaleForceMeter(gateTan));
        REQUIRE(games::TanGameTestAccess::gateStatesDistinct(gateTan));
        REQUIRE(games::TanGameTestAccess::pauseRequiresNewSample(gateTan));
        REQUIRE(games::TanGameTestAccess::configurationSynchronizesGeometry(gateTan));
        gateTan.stop();
        Track gateTrack(Track::Mode::Cotangent);
        gateTrack.resize(640, 480);
        gateTrack.start();
        REQUIRE(TrackAccess::gateStatesDistinct(gateTrack));
        gateTrack.stop();
    }
    for (const auto mode : {Track::Mode::Cotangent, Track::Mode::Trapezoid, Track::Mode::Mixed}) {
        Track track(mode);
        track.resize(640, 480);
        track.setTrackWidth(0.48);
        REQUIRE(std::abs(track.trackWidth() - 0.48) < 1e-9);
        for (int time = 0; time < 36; ++time) {
            TrackAccess::elapsed(track, time * 0.5);
            for (int x = 0; x <= 640; x += 8) {
                const double y = TrackAccess::target(track, x);
                REQUIRE(std::isfinite(y) && y >= 9.6 - 1e-8 && y <= 470.4 + 1e-8);
            }
        }
        TrackAccess::elapsed(track, 1.0);
        const double before = TrackAccess::target(track, mode == Track::Mode::Mixed ? 160 : 0);
        track.setTrackWidth(0.12);
        const double after = TrackAccess::target(track, mode == Track::Mode::Mixed ? 160 : 0);
        REQUIRE(std::abs(after - 240.0) < std::abs(before - 240.0));
        track.setTrackWidth(std::numeric_limits<double>::quiet_NaN());
        REQUIRE(std::abs(track.trackWidth() - 0.12) < 1e-9);
        track.setDifficultyLevel(1);
        REQUIRE(std::abs(TrackAccess::tolerance(track) - 0.22) < 1e-9);
        track.setDifficultyLevel(5);
        REQUIRE(std::abs(TrackAccess::tolerance(track) - 0.10) < 1e-9);
        // BF-106: no sample, or a stale sample after a blocked GUI, cannot
        // advance the target or award points; a fresh sample resumes tracking.
        track.start();
        track.update(0.05);
        REQUIRE(TrackAccess::stale(track) && TrackAccess::elapsed(track) == 0.0);
        track.handleSensorInput(50.0);
        track.update(0.05);
        REQUIRE(!TrackAccess::stale(track) && TrackAccess::elapsed(track) > 0.0);
        const double elapsed = TrackAccess::elapsed(track);
        const double phase = TrackAccess::phase(track);
        const int score = track.getScore();
        QThread::msleep(400);
        track.update(0.01);
        REQUIRE(TrackAccess::stale(track) && TrackAccess::elapsed(track) == elapsed);
        REQUIRE(TrackAccess::phase(track) == phase && track.getScore() == score);
        track.handleSensorInput(50.0);
        track.update(0.01);
        REQUIRE(TrackAccess::elapsed(track) > elapsed);
        REQUIRE(TrackAccess::pauseRequiresNewSample(track));
        REQUIRE(TrackAccess::resizePreservesFrozenGeometry(track));
        REQUIRE(TrackAccess::widthChangesSynchronizePresentation(track));
        track.stop();
    }

    // BF-117/118/119/120: preserve configuration, require neutral, and
    // capture the force at the actual press edge rather than a later sample.
    class FlappyScoreTestGame final : public games::FlappyBirdGame {
    public:
        using games::FlappyBirdGame::setScore;
    };
    FlappyScoreTestGame flap;
    flap.resize(640, 480);
    flap.setDifficultyLevel(3);
    flap.setGameSpeed(1.4f);
    flap.start();
    REQUIRE(flap.getDifficultyLevel() == 3);
    REQUIRE(std::abs(flap.getGameSpeed() - 1.4f) < 1e-6f);
    flap.handleSensorInput(100.0);
    flap.update(0.01);
    REQUIRE(flap.birdVerticalVelocity() == 0.0); // high at startup cannot start flight
    flap.handleSensorInput(0.0);
    flap.update(0.1);
    REQUIRE(flap.birdVerticalVelocity() == 0.0);
    flap.handleSensorInput(100.0);
    flap.handleSensorInput(0.0); // newer sample must not reduce latched impulse
    flap.update(0.01);
    REQUIRE(flap.birdVerticalVelocity() < -290.0);
    flap.handleSensorInput(100.0);
    flap.pause(); // cancel the pending impulse
    flap.resume();
    flap.handleSensorInput(100.0);
    const double beforeFlap = flap.birdVerticalVelocity();
    flap.update(0.01);
    REQUIRE(flap.birdVerticalVelocity() == beforeFlap);
    flap.handleSensorInput(8.0);
    flap.update(0.01);
    REQUIRE(flap.birdVerticalVelocity() > beforeFlap); // gravity resumes without a phantom flap
    flap.setScore(20);
    flap.setDifficultyLevel(4);
    REQUIRE(flap.getScore() == 20);
    flap.stop();

    // BF-122/123/124/126: phase boundaries, consistent scene scaling and
    // progression, and no enemy motion after the fatal obstacle collision.
    games::MarioGame interpolationMario;
    interpolationMario.resize(640, 480);
    REQUIRE(games::MarioGameTestAccess::interpolatedObjects(interpolationMario));
    games::MarioGame arcadeMario;
    arcadeMario.resize(640, 480);
    REQUIRE(!games::MarioGameTestAccess::directInput(arcadeMario, 100.0));
    arcadeMario.start();
    REQUIRE(games::MarioGameTestAccess::edgeJump(arcadeMario));
    REQUIRE(games::MarioGameTestAccess::landingCharge(arcadeMario));
    const double initialInterval = games::MarioGameTestAccess::spawnInterval(arcadeMario);
    games::MarioGameTestAccess::levelUp(arcadeMario);
    REQUIRE(games::MarioGameTestAccess::spawnInterval(arcadeMario) < initialInterval);
    const double smallTravel = games::MarioGameTestAccess::collectibleTravel(arcadeMario);
    arcadeMario.resize(1280, 480);
    REQUIRE(std::abs(games::MarioGameTestAccess::collectibleTravel(arcadeMario) - 2.0 * smallTravel) < 1e-6);
    arcadeMario.pause();
    REQUIRE(!games::MarioGameTestAccess::directInput(arcadeMario, 100.0));
    arcadeMario.resume();
    arcadeMario.handleSensorInput(0.0);
    REQUIRE(games::MarioGameTestAccess::finalCollisionFreezesEnemies(arcadeMario));

    // Reaction Force: one HX711 channel, neutral arming, reaction timing,
    // target-force band, false-start handling, persistence and fail-closed timeout.
    std::unique_ptr<games::GameEngine> reactionBase(
        games::createGame(QStringLiteral("reaction_force")));
    auto* reaction = dynamic_cast<games::ReactionForceGame*>(reactionBase.get());
    REQUIRE(reaction != nullptr);
    REQUIRE(reaction->gameName().contains(QStringLiteral("Reaction Force")));
    reaction->resize(640, 480);
    reaction->setDifficultyLevel(3);
    REQUIRE(reaction->difficultyLevel() == 3);
    reaction->start();
    REQUIRE(reaction->phase() == games::ReactionForceGame::AwaitNeutral);
    reaction->handleSensorInput(20.0);
    REQUIRE(reaction->awaitingNeutral());
    reaction->handleSensorInput(0.0);
    REQUIRE(!reaction->awaitingNeutral());
    REQUIRE(reaction->phase() == games::ReactionForceGame::Delay);

    // A valid pulse inside the reaction window and target force band scores.
    games::ReactionForceGameTestAccess::prepareGo(*reaction, 0.18);
    reaction->handleSensorInput(reaction->targetForcePercent());
    REQUIRE(reaction->pulseActive());
    games::ReactionForceGameTestAccess::completePulse(*reaction, 0.16);
    REQUIRE(reaction->hits() == 1);
    REQUIRE(reaction->misses() == 0);
    REQUIRE(reaction->perfectHits() == 1);
    REQUIRE(reaction->combo() == 1);
    REQUIRE(reaction->getScore() > 0);
    REQUIRE(reaction->lastGrade() == games::ReactionForceGame::Perfect);
    REQUIRE(reaction->hasAchievement(QStringLiteral("first_hit")));
    REQUIRE(reaction->hasAchievement(QStringLiteral("first_perfect")));

    // Exercise the complete vector scene at portrait, compact, HD and QHD
    // sizes. Rendering must remain safe while the simulation keeps running.
    games::ReactionForceGameTestAccess::renderAt(*reaction, 320, 480);
    games::ReactionForceGameTestAccess::renderAt(*reaction, 320, 240);
    games::ReactionForceGameTestAccess::renderAt(*reaction, 1920, 1080);
    games::ReactionForceGameTestAccess::renderAt(*reaction, 2560, 1440);
    REQUIRE(reaction->isRunning());

    // An impulse before the visual GO cue is a false start and requires neutral re-arming.
    reaction->handleSensorInput(70.0);
    REQUIRE(reaction->falseStarts() == 1);
    REQUIRE(reaction->misses() == 1);
    REQUIRE(reaction->awaitingNeutral());
    reaction->handleSensorInput(0.0);
    REQUIRE(!reaction->awaitingNeutral());

    // Reconnection timeout cancels pending actions and cannot create a hit.
    const int reactionHitsBeforeTimeout = reaction->hits();
    games::ReactionForceGameTestAccess::expireSignal(*reaction);
    REQUIRE(!reaction->hasFreshSignal());
    REQUIRE(reaction->awaitingNeutral());
    REQUIRE(reaction->phase() == games::ReactionForceGame::AwaitNeutral);
    REQUIRE(reaction->hits() == reactionHitsBeforeTimeout);
    reaction->handleSensorInput(90.0);
    REQUIRE(reaction->awaitingNeutral());
    reaction->handleSensorInput(0.0);
    REQUIRE(!reaction->awaitingNeutral());
    reaction->handleSensorInput(std::numeric_limits<double>::quiet_NaN());
    REQUIRE(reaction->hasFreshSignal());

    // A real stall before the next sample must not arm a synthetic high pulse.
    games::ReactionForceGameTestAccess::prepareGo(*reaction,0.2);
    QThread::msleep(400);
    reaction->handleSensorInput(90.0);
    REQUIRE(reaction->awaitingNeutral() && !reaction->pulseActive());
    reaction->handleSensorInput(0.0);
    REQUIRE(reaction->phase()==games::ReactionForceGame::Delay);

    // Correct timing with force outside the target band must still be a miss.
    games::ReactionForceGameTestAccess::prepareGo(*reaction, 0.20);
    reaction->handleSensorInput(reaction->targetUpperPercent() + 5.0);
    games::ReactionForceGameTestAccess::completePulse(*reaction, 0.16);
    REQUIRE(reaction->hits() == 1);
    REQUIRE(reaction->misses() == 2);
    REQUIRE(reaction->trialIndex() == 2);
    REQUIRE(reaction->statusText().contains(QStringLiteral("Za mocno")));

    // A pulse shorter than the accepted duration is rejected as well.
    games::ReactionForceGameTestAccess::prepareGo(*reaction, 0.20);
    reaction->handleSensorInput(reaction->targetForcePercent());
    games::ReactionForceGameTestAccess::completePulse(*reaction, 0.03);
    REQUIRE(reaction->hits() == 1);
    REQUIRE(reaction->misses() == 3);
    REQUIRE(reaction->trialIndex() == 3);
    REQUIRE(reaction->statusText().contains(QStringLiteral("Za krótko")));
    games::ReactionForceGameTestAccess::prepareGo(*reaction, 0.20);
    games::ReactionForceGameTestAccess::hold(*reaction);
    REQUIRE(reaction->misses() == 4 && reaction->trialIndex() == 4);
    REQUIRE(reaction->awaitingNeutral());
    reaction->handleSensorInput(0.0);
    REQUIRE(reaction->phase() == games::ReactionForceGame::Delay);
    reaction->stop();

    // Balance Tower: one sensor, neutral arming, gesture placement, stability,
    // campaign progression and fail-closed timeout.
    std::unique_ptr<games::GameEngine> balanceBase(games::createGame(QStringLiteral("balance_tower")));
    auto* balance = dynamic_cast<games::BalanceTowerGame*>(balanceBase.get());
    REQUIRE(balance != nullptr);
    REQUIRE(balance->gameName().contains(QStringLiteral("Balance Tower")));
    balance->resize(640, 480);
    balance->start();
    balance->resize(1920, 1080);
    REQUIRE(balance->isRunning());
    balance->resize(640, 480);
    REQUIRE(balance->awaitingNeutral());
    balance->handleSensorInput(20.0);
    REQUIRE(!balance->awaitingNeutral());
    balance->handleSensorInput(0.0);
    REQUIRE(games::BalanceTowerGameTestAccess::targetPositionGoal(*balance) == -0.42);
    balance->handleSensorInput(80.0);
    REQUIRE(games::BalanceTowerGameTestAccess::targetPositionGoal(*balance) == 0.42);
    balance->handleSensorInput(81.0);
    REQUIRE(games::BalanceTowerGameTestAccess::targetPositionGoal(*balance) == 0.42);
    balance->handleSensorInput(70.0);
    const double requestedTowerPosition = games::BalanceTowerGameTestAccess::targetPositionGoal(*balance);
    REQUIRE(requestedTowerPosition > 0.0);
    REQUIRE(std::abs(balance->targetPosition()) < std::abs(requestedTowerPosition));
    games::BalanceTowerGameTestAccess::advance(*balance, 1.0 / 120.0);
    REQUIRE(balance->targetPosition() > 0.0);
    REQUIRE(balance->targetPosition() < requestedTowerPosition);
    balance->handleSensorInput(20.0);
    balance->handleSensorInput(90.0);
    games::BalanceTowerGameTestAccess::advance(*balance, 0.20);
    balance->handleSensorInput(55.0);
    REQUIRE(games::BalanceTowerGameTestAccess::targetPositionGoal(*balance) == requestedTowerPosition);
    balance->handleSensorInput(20.0);
    REQUIRE(balance->placedBlocks() == 2);
    REQUIRE(balance->livesRemaining() == 3);
    REQUIRE(balance->hasAchievement(QStringLiteral("first_block")));
    REQUIRE(balance->stability() >= 0.0 && balance->stability() <= 1.0);
    // A long high-force gesture switches the active placement axis.
    balance->handleSensorInput(90.0);
    for (int sample = 0; sample < 9; ++sample) {
        games::BalanceTowerGameTestAccess::advance(*balance, 0.10);
        balance->handleSensorInput(90.0);
    }
    balance->handleSensorInput(20.0);
    REQUIRE(balance->depthAxisActive());
    // A missing sample freezes game progression and requires neutral re-arming.
    QThread::msleep(400);
    games::BalanceTowerGameTestAccess::advance(*balance, 0.01);
    REQUIRE(!balance->hasFreshSignal());
    REQUIRE(balance->awaitingNeutral());
    const int blocksBeforeStalePlacement = balance->placedBlocks();
    games::BalanceTowerGameTestAccess::placeBlock(*balance);
    REQUIRE(balance->placedBlocks() == blocksBeforeStalePlacement);
    balance->handleSensorInput(20.0);
    REQUIRE(!balance->awaitingNeutral());
    balance->handleSensorInput(std::numeric_limits<double>::quiet_NaN());
    REQUIRE(balance->hasFreshSignal());
    // Campaign progression assumes a live sensor stream. Refresh the actual
    // input through the public entry point before each placement; QSettings
    // persistence and a loaded CI runner can exceed the 350 ms freshness window.
    for (int round = 0; round < 3; ++round) {
        const int remaining = round == 0 ? 11 : 12;
        for (int block = 0; block < remaining; ++block) {
            balance->handleSensorInput(20.0);
            REQUIRE(balance->hasFreshSignal());
            const int before = balance->placedBlocks();
            games::BalanceTowerGameTestAccess::placeBlock(*balance);
            const bool last = block + 1 == remaining;
            REQUIRE(balance->placedBlocks() == (last && round < 2 ? 1 : before + 1));
        }
    }
    REQUIRE(balance->roundCompleted());
    REQUIRE(balance->sessionState() == games::GameEngine::SessionState::Completed);
    REQUIRE(balance->hasAchievement(QStringLiteral("tower_master")));
    balance->stop();

    {
        games::PrecisionCraneGame batch;
        batch.resize(640, 480);
        batch.start();
        batch.handleTimedInput(0, 1000000000ULL);
        batch.handleTimedInput(90, 1010000000ULL);
        batch.handleTimedInput(0, 1110000000ULL);
        REQUIRE(batch.controlAxis() == games::PrecisionCraneGame::HorizontalAxis);
        batch.handleTimedInput(90, 1200000000ULL);
        for (int i = 1; i <= 4; ++i)
            batch.handleTimedInput(90, 1200000000ULL + i*200000000ULL);
        batch.handleTimedInput(45, 2050000000ULL);
        batch.handleTimedInput(0, 2060000000ULL);
        REQUIRE(batch.controlAxis() == games::PrecisionCraneGame::VerticalAxis);
        batch.handleTimedInput(0, 2070000000ULL);
        REQUIRE(batch.controlAxis() == games::PrecisionCraneGame::VerticalAxis);
        batch.stop();
    }

    // The entire burst is delivered before a simulation tick.
    {
        games::BalanceTowerGame batch;
        batch.start();
        const int before = batch.placedBlocks();
        batch.handleTimedInput(20, 1000000000ULL);
        batch.handleTimedInput(90, 1010000000ULL);
        batch.handleTimedInput(20, 1050000000ULL);
        REQUIRE(batch.placedBlocks() == before);
        batch.handleTimedInput(90, 1060000000ULL);
        batch.handleTimedInput(20, 1210000000ULL);
        REQUIRE(batch.placedBlocks() == before + 1);
        batch.stop();
    }

    // One-axis force steering, wide dead zone, hand switching and fail-closed timeout.
    {
        for (int row = 0; row < 32; ++row) {
            const int column = games::aim::spikeColumn(4,row);
            REQUIRE(column == (row%8 < 4 ? 3 : 5));
            REQUIRE(games::aim::columnX(320,40,column) == (column==3 ? 280 : 360));
        }
        REQUIRE(games::aim::columnX(320,20,4.5) == 330);
        REQUIRE(games::aim::flightY(400,-200,260,1.0) == 330);
        REQUIRE(games::aim::flightY(400,-200,260,0.0) == 400);
    }
    std::unique_ptr<games::GameEngine> forceMazeBase(games::createGame(QStringLiteral("force_maze")));
    auto* forceMaze = dynamic_cast<games::ForceMazeGame*>(forceMazeBase.get());
    REQUIRE(forceMaze != nullptr);
    REQUIRE(forceMaze->gameName().contains(QStringLiteral("Force Maze")));
    forceMaze->resize(640, 480);
    forceMaze->start();
    forceMaze->resize(1920, 1080);
    REQUIRE(forceMaze->isRunning());
    forceMaze->resize(640, 480);
    forceMaze->setLeftHanded(false); // Keep the regression independent of saved user preference.
    REQUIRE(forceMaze->awaitingNeutral());
    forceMaze->handleSensorInput(20.0);
    REQUIRE(!forceMaze->awaitingNeutral());
    REQUIRE(std::abs(forceMaze->targetColumn() - 4.0) < 0.001);
    forceMaze->handleSensorInput(0.0);
    REQUIRE(std::abs(forceMaze->targetColumn() - 1.0) < 0.001);
    // The complete 10–30% dead zone must preserve the previous target,
    // rather than snapping the player back to the corridor centre.
    forceMaze->handleSensorInput(10.0);
    REQUIRE(std::abs(forceMaze->targetColumn() - 1.0) < 0.001);
    const double positionBeforeNeutral = forceMaze->playerColumn();
    forceMaze->handleSensorInput(20.0);
    REQUIRE(std::abs(forceMaze->targetColumn() - 1.0) < 0.001);
    games::ForceMazeGameTestAccess::advance(*forceMaze, 0.01);
    REQUIRE(forceMaze->playerColumn() < positionBeforeNeutral);
    REQUIRE(std::abs(forceMaze->targetColumn() - 1.0) < 0.001);
    forceMaze->handleSensorInput(30.0);
    REQUIRE(std::abs(forceMaze->targetColumn() - 1.0) < 0.001);
    forceMaze->handleSensorInput(30.1);
    REQUIRE(forceMaze->targetColumn() > 4.0);
    forceMaze->handleSensorInput(100.0);
    REQUIRE(std::abs(forceMaze->targetColumn() - 7.0) < 0.001);

    // Switching hands reverses the direction, persists the preference and
    // requires a neutral sample before accepting further steering.
    forceMaze->setLeftHanded(true);
    REQUIRE(forceMaze->isLeftHanded());
    REQUIRE(forceMaze->awaitingNeutral());
    forceMaze->handleSensorInput(20.0);
    REQUIRE(!forceMaze->awaitingNeutral());
    forceMaze->handleSensorInput(0.0);
    REQUIRE(std::abs(forceMaze->targetColumn() - 7.0) < 0.001);
    forceMaze->handleSensorInput(100.0);
    REQUIRE(std::abs(forceMaze->targetColumn() - 1.0) < 0.001);
    forceMaze->setLeftHanded(false);
    REQUIRE(!forceMaze->isLeftHanded());
    forceMaze->handleSensorInput(20.0); // Re-arm in the neutral band after switching.
    REQUIRE(!forceMaze->awaitingNeutral());
    forceMaze->handleSensorInput(0.0); // Right-hand mapping: low force steers left.
    REQUIRE(forceMaze->targetColumn() < 4.0);
    // A near-neutral left input moves the player without immediately steering
    // outside the first corridor row during this short deterministic check.
    forceMaze->handleSensorInput(9.9);
    games::ForceMazeGameTestAccess::advance(*forceMaze, 0.25);
    REQUIRE(forceMaze->hasFreshSignal());
    REQUIRE(forceMaze->playerColumn() < 4.0);
    REQUIRE(forceMaze->progressRows() > 0.0);
    QThread::msleep(400);
    games::ForceMazeGameTestAccess::advance(*forceMaze, 0.01);
    REQUIRE(!forceMaze->hasFreshSignal());
    const double forceMazeFrozenProgress = forceMaze->progressRows();
    games::ForceMazeGameTestAccess::advance(*forceMaze, 0.50);
    REQUIRE(std::abs(forceMaze->progressRows() - forceMazeFrozenProgress) < 0.0001);
    forceMaze->handleSensorInput(90.0);
    REQUIRE(forceMaze->awaitingNeutral());
    forceMaze->handleSensorInput(20.0); // Fresh neutral sample re-arms after timeout.
    REQUIRE(!forceMaze->awaitingNeutral());
    forceMaze->handleSensorInput(std::numeric_limits<double>::quiet_NaN());
    REQUIRE(forceMaze->hasFreshSignal());
    forceMaze->stop();

    // Achievement milestones are cumulative and persisted independently of
    // the current run; a clean five-level campaign unlocks its own distinction.
    std::unique_ptr<games::GameEngine> forceMazeAchievementsBase(
        games::createGame(QStringLiteral("force_maze")));
    auto* forceMazeAchievements =
        dynamic_cast<games::ForceMazeGame*>(forceMazeAchievementsBase.get());
    REQUIRE(forceMazeAchievements != nullptr);
    forceMazeAchievements->start();
    for (int row = 0; row < 10; ++row)
        games::ForceMazeGameTestAccess::collectCrystal(*forceMazeAchievements, row);
    REQUIRE(forceMazeAchievements->hasAchievement(QStringLiteral("first_crystal")));
    REQUIRE(forceMazeAchievements->hasAchievement(QStringLiteral("crystal_collector")));
    for (int level = 0; level < 5; ++level)
        games::ForceMazeGameTestAccess::completeLevel(*forceMazeAchievements);
    REQUIRE(forceMazeAchievements->campaignCompleted());
    REQUIRE(forceMazeAchievements->hasAchievement(QStringLiteral("three_clean_levels")));
    REQUIRE(forceMazeAchievements->hasAchievement(QStringLiteral("level_three")));
    REQUIRE(forceMazeAchievements->hasAchievement(QStringLiteral("level_five")));
    REQUIRE(forceMazeAchievements->hasAchievement(QStringLiteral("maze_master")));
    REQUIRE(forceMazeAchievements->hasAchievement(QStringLiteral("untouched_campaign")));
    REQUIRE(forceMazeAchievements->personalBestLevel() >= 5);
    forceMazeAchievements->stop();

    std::unique_ptr<games::GameEngine> arkanoid(games::createGame(QStringLiteral("arkanoid")));
    auto* arkanoidGame = dynamic_cast<games::ArkanoidGame*>(arkanoid.get());
    REQUIRE(arkanoidGame != nullptr);
    arkanoidGame->resize(640, 480);
    arkanoidGame->setDifficultyLevel(5);
    REQUIRE(arkanoidGame->getDifficultyLevel() == 5);
    arkanoidGame->setDifficultyLevel(0);
    REQUIRE(arkanoidGame->getDifficultyLevel() == 1);
    arkanoidGame->start();
    for(int elapsed=0;elapsed<1800;elapsed+=100){arkanoidGame->handleSensorInput(50.0);waitForEvents(100);}
    REQUIRE(arkanoidGame->getScore() > 0); // Ball must hit at least one brick.
    arkanoidGame->resize(1920, 1080);
    REQUIRE(arkanoidGame->isRunning());
    arkanoidGame->resize(640, 480);
    arkanoidGame->stop();

    std::unique_ptr<games::GameEngine> tan(games::createGame(QStringLiteral("tan")));
    auto* tanGame = dynamic_cast<games::TanGame*>(tan.get());
    REQUIRE(tanGame != nullptr);
    tanGame->setDifficultyLevel(5);
    REQUIRE(tanGame->getDifficultyLevel() == 5);
    tanGame->setDifficultyLevel(0);
    REQUIRE(tanGame->getDifficultyLevel() == 1);
    tanGame->resize(640, 480);
    tanGame->start();
    tanGame->handleSensorInput(35.0);
    tanGame->resize(1920, 1080);
    REQUIRE(tanGame->isRunning());
    tanGame->resize(640, 480);
    tanGame->update(std::numeric_limits<double>::max());
    REQUIRE(tanGame->isRunning());
    tanGame->update(std::numeric_limits<double>::quiet_NaN());
    tanGame->update(std::numeric_limits<double>::infinity());
    tanGame->update(-1.0);
    tanGame->handleSensorInput(std::numeric_limits<double>::quiet_NaN());
    tanGame->handleSensorInput(std::numeric_limits<double>::infinity());
    REQUIRE(tanGame->isRunning());
    tanGame->stop();

    std::unique_ptr<games::GameEngine> sinus(games::createGame(QStringLiteral("sin_game")));
    auto* sinusGame = dynamic_cast<games::SinGame*>(sinus.get());
    REQUIRE(sinusGame != nullptr);
    sinusGame->resize(640, 480);
    sinusGame->start();
    sinusGame->handleSensorInput(35.0);
    sinusGame->setWaveformMode(0);
    REQUIRE(sinusGame->waveformMode() == 0);
    sinusGame->setWaveformMode(1);
    REQUIRE(sinusGame->waveformMode() == 1);
    sinusGame->setWaveformMode(2);
    REQUIRE(sinusGame->waveformMode() == 2);
    sinusGame->setWaveformMode(3);
    REQUIRE(sinusGame->waveformMode() == 3);
    sinusGame->setWaveformMode(4);
    REQUIRE(sinusGame->waveformMode() == 4);
    sinusGame->setWaveformMode(99);
    REQUIRE(sinusGame->waveformMode() == 4);
    sinusGame->setDifficultyLevel(5);
    REQUIRE(sinusGame->getDifficultyLevel() == 5);
    sinusGame->setDifficultyLevel(0);
    REQUIRE(sinusGame->getDifficultyLevel() == 1);
    sinusGame->setForceCalibration(10.0, 90.0);
    REQUIRE(std::abs(sinusGame->forceCalibrationMinimum() - 10.0) < 1e-9);
    REQUIRE(std::abs(sinusGame->forceCalibrationMaximum() - 90.0) < 1e-9);
    sinusGame->setAutomaticDifficulty(true);
    REQUIRE(sinusGame->automaticDifficulty());
    sinusGame->setAutomaticDifficulty(false);
    REQUIRE(!sinusGame->automaticDifficulty());
    sinusGame->resize(1920, 1080);
    REQUIRE(sinusGame->isRunning());
    sinusGame->resize(640, 480);
    sinusGame->update(std::numeric_limits<double>::max());
    REQUIRE(sinusGame->isRunning());
    sinusGame->update(std::numeric_limits<double>::quiet_NaN());
    sinusGame->update(std::numeric_limits<double>::infinity());
    sinusGame->update(-1.0);
    sinusGame->handleSensorInput(std::numeric_limits<double>::quiet_NaN());
    sinusGame->handleSensorInput(std::numeric_limits<double>::infinity());
    REQUIRE(sinusGame->isRunning());
    sinusGame->stop();

    // Calibration rejection is transactional, and arithmetic overflow is
    // not reported as a successful force sample.
    {
        games::SinGame calibrationSin;
        calibrationSin.start();
        REQUIRE(games::SinGameTestAccess::rejectsCalibrationOverflow(calibrationSin));
        calibrationSin.stop();
        games::TanGame calibrationTan;
        calibrationTan.start();
        REQUIRE(games::TanGameTestAccess::rejectsCalibrationOverflow(calibrationTan));
        calibrationTan.stop();
    }

    // BF-098: a stalled GUI cannot extend a force sample's freshness.
    // Block event delivery, then execute only a small simulation step.
    for (const auto& gameId : {QStringLiteral("sin_game"), QStringLiteral("tan")}) {
        std::unique_ptr<games::GameEngine> staleGame(games::createGame(gameId));
        REQUIRE(staleGame != nullptr);
        staleGame->resize(640, 480);
        staleGame->start();
        staleGame->handleSensorInput(50.0);
        const int beforeStall = staleGame->getScore();
        QThread::msleep(450);
        for (int step = 0; step < 3; ++step) {
            if (auto* sin = dynamic_cast<games::SinGame*>(staleGame.get()))
                sin->update(0.1);
            else if (auto* tan = dynamic_cast<games::TanGame*>(staleGame.get()))
                tan->update(0.1);
        }
        // The expired input must not accrue a score. The diagnostic is
        // observable in the public game status through the test accessor.
        if (auto* tan = dynamic_cast<games::TanGame*>(staleGame.get()))
            REQUIRE(games::TanGameTestAccess::staleAfterStall(*tan));
        if (auto* sin = dynamic_cast<games::SinGame*>(staleGame.get()))
            REQUIRE(games::SinGameTestAccess::staleAfterStall(*sin));
        REQUIRE(staleGame->getScore() == beforeStall);
        staleGame->stop();
    }

    // Mario Run: sensor-only double jump, enemies, lives and animated world.
    std::unique_ptr<games::GameEngine> marioBase(games::createGame(QStringLiteral("mario")));
    auto* mario = dynamic_cast<games::MarioGame*>(marioBase.get());
    REQUIRE(mario != nullptr);
    mario->resize(640, 480);
    mario->start();
    REQUIRE(mario->livesRemaining() == 3);
    REQUIRE(mario->coinsCollected() == 0);
    const double initialScroll = mario->worldScrollDistance();
    const double initialAnimation = mario->animationClock();
    mario->handleSensorInput(0.0);
    waitForEvents(120);
    REQUIRE(mario->worldScrollDistance() > initialScroll);
    REQUIRE(mario->animationClock() > initialAnimation);
    mario->handleSensorInput(100.0);
    waitForEvents(300);
    REQUIRE(mario->playerCharging());
    REQUIRE(mario->jumpCharge() > 0.0);
    mario->handleSensorInput(0.0);
    REQUIRE(mario->playerVerticalVelocity() < 0.0);
    REQUIRE(mario->doubleJumpAvailable());
    mario->handleSensorInput(100.0);
    REQUIRE(!mario->doubleJumpAvailable());
    REQUIRE(mario->playerVerticalVelocity() < 0.0);
    waitForEvents(2400);
    REQUIRE(mario->activeEnemyCount() >= mario->goombaCount());
    REQUIRE(mario->goombaCount() >= 0);
    REQUIRE(mario->piranhaPlantCount() >= 0);
    REQUIRE(mario->livesRemaining() > 0);
    mario->stop();
    mario->reset();
    REQUIRE(mario->livesRemaining() == 3);
    REQUIRE(mario->coinsCollected() == 0);

    std::unique_ptr<games::GameEngine> flappy(games::createGame(QStringLiteral("flappy")));
    auto* flappyGame = dynamic_cast<games::FlappyBirdGame*>(flappy.get());
    REQUIRE(flappyGame != nullptr);
    const float defaultSpeed = flappyGame->getGameSpeed();
    flappyGame->resize(640, 480);
    flappyGame->start();
    QKeyEvent flappySpace(QEvent::KeyPress, Qt::Key_Space, Qt::NoModifier);
    QApplication::sendEvent(flappyGame, &flappySpace);
    REQUIRE(std::abs(flappyGame->birdVerticalVelocity()) < 1e-9);
    flappyGame->update(std::numeric_limits<double>::max());
    REQUIRE(flappyGame->isRunning());
    flappyGame->update(std::numeric_limits<double>::quiet_NaN());
    flappyGame->update(std::numeric_limits<double>::infinity());
    REQUIRE(flappyGame->isRunning());
    flappyGame->resize(180, 120);
    waitForEvents(80);
    REQUIRE(flappyGame->isRunning()); // Active bird and obstacles survive a compact resize.
    flappyGame->resize(640, 480);
    waitForEvents(80);
    REQUIRE(flappyGame->isRunning());
    flappyGame->resize(1920, 1080);
    REQUIRE(flappyGame->isRunning());
    flappyGame->resize(640, 480);
    flappyGame->stop();
    flappyGame->setGameSpeed(std::numeric_limits<float>::quiet_NaN());
    REQUIRE(std::abs(flappyGame->getGameSpeed() - defaultSpeed) < 1e-6f);

    std::unique_ptr<games::GameEngine> pong(games::createGame(QStringLiteral("pong")));
    auto* pongGame = dynamic_cast<games::PongGame*>(pong.get());
    REQUIRE(pongGame != nullptr);
    pongGame->resize(640, 480);
    pongGame->start();
    REQUIRE(pongGame->paddleHeight() > pongGame->paddleWidth() * 4.0);
    REQUIRE(games::PongGameTestAccess::rejectsEarlyCornerBounce(*pongGame));
    REQUIRE(games::PongGameTestAccess::bouncesAtVisibleSideContact(*pongGame));
    const double referencePaddleAspect = pongGame->paddleHeight() / pongGame->paddleWidth();
    pongGame->resize(1920, 1080);
    REQUIRE(pongGame->paddleHeight() > pongGame->paddleWidth() * 4.0);
    REQUIRE(std::abs(pongGame->paddleHeight() / pongGame->paddleWidth() -
                     referencePaddleAspect) < 1.0);
    pongGame->resize(640, 480);
    pongGame->update(std::numeric_limits<double>::max());
    REQUIRE(pongGame->isRunning()); // Huge finite deltas are bounded before substep conversion.
    pongGame->update(std::numeric_limits<double>::quiet_NaN());
    pongGame->update(std::numeric_limits<double>::infinity());
    REQUIRE(pongGame->isRunning()); // Invalid deltas are ignored.
    pongGame->resize(1920, 1080);
    REQUIRE(pongGame->isRunning());
    pongGame->resize(640, 480);
    pongGame->stop();

    std::unique_ptr<games::GameEngine> galaga(games::createGame(QStringLiteral("galaga")));
    auto* galagaGame = dynamic_cast<games::GalagaGame*>(galaga.get());
    REQUIRE(galagaGame != nullptr);
    galagaGame->resize(640, 480);
    galagaGame->start();
    REQUIRE(galagaGame->livesRemaining() == 3);
    REQUIRE(galagaGame->currentWave() == 1);
    REQUIRE(galagaGame->activeEnemyCount() == 24);
    galagaGame->handleSensorInput(50.0);
    waitForEvents(30);
    const double galagaSensorPosition = galagaGame->playerPositionX();
    QKeyEvent galagaLeft(QEvent::KeyPress, Qt::Key_Left, Qt::NoModifier);
    QApplication::sendEvent(galagaGame, &galagaLeft);
    waitForEvents(80);
    REQUIRE(std::abs(galagaGame->playerPositionX() - galagaSensorPosition) < 0.01);
    QKeyEvent galagaFireDown(QEvent::KeyPress, Qt::Key_Space, Qt::NoModifier);
    QKeyEvent galagaFireUp(QEvent::KeyRelease, Qt::Key_Space, Qt::NoModifier);
    QApplication::sendEvent(galagaGame, &galagaFireDown);
    for (int sample = 0; sample < 9; ++sample) {
        galagaGame->handleSensorInput(50.0);
        waitForEvents(100);
    } // Fresh tensometer samples keep automatic fire armed.
    QApplication::sendEvent(galagaGame, &galagaFireUp);
    REQUIRE(galagaGame->isRunning());
    REQUIRE(galagaGame->getScore() > 0); // A player shot must hit an enemy.
    galagaGame->resize(180, 120);
    waitForEvents(80);
    REQUIRE(galagaGame->isRunning());
    galagaGame->resize(640, 480);
    waitForEvents(80);
    REQUIRE(galagaGame->isRunning());
    galagaGame->resize(1920, 1080);
    REQUIRE(galagaGame->isRunning());
    galagaGame->resize(640, 480);
    REQUIRE(galagaGame->livesRemaining() > 0);
    galagaGame->stop();
    galagaGame->reset();
    REQUIRE(galagaGame->livesRemaining() == 3);
    REQUIRE(galagaGame->currentWave() == 1);
    REQUIRE(galagaGame->activeEnemyCount() == 24);

    // EMP is edge-triggered, consumes one charge, clears hostile fire and
    // wipes the first-wave formation; wave progression then rebuilds enemies.
    std::unique_ptr<games::GameEngine> galagaPulse(games::createGame(QStringLiteral("galaga")));
    auto* galagaPulseGame = dynamic_cast<games::GalagaGame*>(galagaPulse.get());
    REQUIRE(galagaPulseGame != nullptr);
    galagaPulseGame->resize(640, 480);
    galagaPulseGame->start();
    REQUIRE(galagaPulseGame->specialCharges() == 2);
    QKeyEvent galagaSpace(QEvent::KeyPress, Qt::Key_Space, Qt::NoModifier);
    QKeyEvent galagaX(QEvent::KeyPress, Qt::Key_X, Qt::NoModifier);
    QApplication::sendEvent(galagaPulseGame, &galagaSpace);
    QApplication::sendEvent(galagaPulseGame, &galagaX);
    REQUIRE(galagaPulseGame->specialCharges() == 2);
    REQUIRE(galagaPulseGame->activeProjectileCount() == 0);
    for (int sample = 0; sample < 6; ++sample) {
        galagaPulseGame->handleSensorInput(98.0);
        waitForEvents(100);
    }
    galagaPulseGame->handleSensorInput(20.0); // Neutral release completes the timed EMP gesture.
    REQUIRE(galagaPulseGame->specialCharges() == 1);
    REQUIRE(galagaPulseGame->activeEnemyCount() == 0);
    waitForEvents(80);
    REQUIRE(galagaPulseGame->currentWave() == 2);
    REQUIRE(galagaPulseGame->activeEnemyCount() > 0);
    galagaPulseGame->stop();

    // The first deterministic hostile shot is aligned with the far-right
    // sensor position. It must remove exactly one life and leave the session
    // active; the post-hit protection then recentres the player.
    std::unique_ptr<games::GameEngine> galagaHit(games::createGame(QStringLiteral("galaga")));
    auto* galagaHitGame = dynamic_cast<games::GalagaGame*>(galagaHit.get());
    REQUIRE(galagaHitGame != nullptr);
    galagaHitGame->resize(640, 480);
    galagaHitGame->start();
    galagaHitGame->handleSensorInput(100.0);
    // Wait for the first hit rather than assuming a fixed wall-clock time:
    // CI load and event-loop scheduling can move the collision by several frames.
    for (int attempt = 0; attempt < 500 && galagaHitGame->livesRemaining() == 3; ++attempt) {
        galagaHitGame->handleSensorInput(100.0);
        waitForEvents(10);
    }
    REQUIRE(galagaHitGame->livesRemaining() == 2);
    REQUIRE(galagaHitGame->isRunning());
    const double protectionAtHit = galagaHitGame->hitProtectionRemaining();
    REQUIRE(protectionAtHit > 0.0);
    waitForEvents(50);
    REQUIRE(galagaHitGame->livesRemaining() == 2);
    REQUIRE(galagaHitGame->hitProtectionRemaining() > 0.0);
    REQUIRE(galagaHitGame->hitProtectionRemaining() < protectionAtHit);
    galagaHitGame->stop();

    std::unique_ptr<games::GameEngine> archer(games::createGame(QStringLiteral("archer")));
    auto* archerGame = dynamic_cast<games::ArcherGame*>(archer.get());
    REQUIRE(archerGame != nullptr);
    archerGame->resize(640, 480);
    archerGame->start();
    archerGame->handleSensorInput(76.0);
    QKeyEvent archerFire(QEvent::KeyPress, Qt::Key_Space, Qt::NoModifier);
    QApplication::sendEvent(archerGame, &archerFire);
    const auto refreshArcherSensor = [archerGame](int milliseconds, double force) {
        for (int elapsed = 0; elapsed < milliseconds; elapsed += 100) {
            archerGame->handleSensorInput(force);
            waitForEvents(100);
        }
    };
    refreshArcherSensor(350, 76.0);
    REQUIRE(archerGame->shotsFired() == 0); // Keyboard input must not release an arrow.
    refreshArcherSensor(3200, 76.0); // Keep the sensor fresh through the 2.4 s timer and flight.
    REQUIRE(archerGame->isRunning());
    REQUIRE(archerGame->shotsFired() >= 1);
    REQUIRE(archerGame->getScore() >= 10); // The aimed automatic arrow must hit the target.
    REQUIRE(archerGame->targetSpeed() > 55.0); // Successful hits increase target difficulty.
    archerGame->resize(180, 120);
    waitForEvents(80);
    REQUIRE(archerGame->isRunning());
    archerGame->resize(640, 480);
    waitForEvents(80);
    REQUIRE(archerGame->isRunning());
    archerGame->resize(1920, 1080);
    REQUIRE(archerGame->isRunning());
    archerGame->resize(640, 480);
    archerGame->stop();

    // A deliberately low aim must miss cleanly and retire the arrow.
    std::unique_ptr<games::GameEngine> archerMiss(games::createGame(QStringLiteral("archer")));
    auto* archerMissGame = dynamic_cast<games::ArcherGame*>(archerMiss.get());
    REQUIRE(archerMissGame != nullptr);
    archerMissGame->resize(640, 480);
    archerMissGame->start();
    const auto refreshMissSensor = [archerMissGame](int milliseconds) {
        for (int elapsed = 0; elapsed < milliseconds; elapsed += 100) {
            archerMissGame->handleSensorInput(0.0);
            waitForEvents(100);
        }
    };
    archerMissGame->handleSensorInput(0.0);
    refreshMissSensor(3500); // Fresh low-force samples keep the timed release armed.
    REQUIRE(archerMissGame->getScore() == 0);
    REQUIRE(archerMissGame->activeArrowCount() == 0);
    archerMissGame->stop();

    // Car Race steering uses filtered, hysteretic lane selection and a timed boost.
    std::unique_ptr<games::GameEngine> carRaceControls(games::createGame(QStringLiteral("car_race")));
    auto* carRaceControlsGame = dynamic_cast<games::CarRaceGame*>(carRaceControls.get());
    REQUIRE(carRaceControlsGame != nullptr);
    carRaceControlsGame->resize(640, 480);
    carRaceControlsGame->start();
    REQUIRE(carRaceControlsGame->currentLane() == 1);
    carRaceControlsGame->handleSensorInput(0.0);
    REQUIRE(carRaceControlsGame->currentLane() == 0);
    QThread::msleep(20);
    carRaceControlsGame->handleSensorInput(50.0);
    REQUIRE(carRaceControlsGame->currentLane() == 1);
    QKeyEvent carRaceLeft(QEvent::KeyPress, Qt::Key_Left, Qt::NoModifier);
    QApplication::sendEvent(carRaceControlsGame, &carRaceLeft);
    REQUIRE(carRaceControlsGame->currentLane() == 1);
    QThread::msleep(20);
    carRaceControlsGame->handleSensorInput(90.0);
    REQUIRE(carRaceControlsGame->currentLane() == 2);
    QThread::msleep(20);
    carRaceControlsGame->handleSensorInput(50.0);
    REQUIRE(carRaceControlsGame->currentLane() == 1);
    carRaceControlsGame->handleSensorInput(std::numeric_limits<double>::quiet_NaN());
    REQUIRE(carRaceControlsGame->currentLane() == 1);
    QKeyEvent carRaceBoost(QEvent::KeyPress, Qt::Key_Space, Qt::NoModifier);
    QApplication::sendEvent(carRaceControlsGame, &carRaceBoost);
    REQUIRE(!carRaceControlsGame->boostActive()); // Keyboard is not a game input.
    for (int sample = 0; sample < 6; ++sample) {
        carRaceControlsGame->handleSensorInput(98.0);
        waitForEvents(100);
    }
    carRaceControlsGame->handleSensorInput(50.0); // Neutral release completes the timed boost gesture.
    REQUIRE(carRaceControlsGame->boostActive());
    REQUIRE(carRaceControlsGame->boostCooldownRemaining() > 0.0);
    const double clockBefore = carRaceControlsGame->animationClock();
    waitForEvents(180);
    REQUIRE(carRaceControlsGame->animationClock() > clockBefore);
    carRaceControlsGame->handleSensorInput(98.0);
    REQUIRE(carRaceControlsGame->currentLane() == 2);
    REQUIRE(carRaceControlsGame->visualLanePosition() >= 0.0);
    REQUIRE(carRaceControlsGame->visualLanePosition() <= 2.0);
    REQUIRE(carRaceControlsGame->passStreak() == 0);
    REQUIRE(carRaceControlsGame->collectiblesCollected() == 0);
    REQUIRE(carRaceControlsGame->difficultyLevel() == 1);
    carRaceControlsGame->stop();

    std::unique_ptr<games::GameEngine> carRace(games::createGame(QStringLiteral("car_race")));
    auto* carRaceGame = dynamic_cast<games::CarRaceGame*>(carRace.get());
    REQUIRE(carRaceGame != nullptr);
    carRaceGame->resize(640, 480);
    carRaceGame->start();
    carRaceGame->handleSensorInput(50.0); // Stay in the first obstacle's deterministic lane.
    // Advance the simulation clock directly in fixed-size steps. Wall-clock
    // waits are unreliable on loaded CI runners because GameEngine deliberately
    // caps large frame deltas instead of simulating time that was not rendered.
    for (int step = 0; step < 600 && carRaceGame->livesRemaining() == 3; ++step) {
        carRaceGame->handleSensorInput(50.0);
        games::CarRaceGameTestAccess::advance(*carRaceGame, 1.0 / 120.0);
    }
    REQUIRE(carRaceGame->livesRemaining() < 3);
    REQUIRE(carRaceGame->isRunning());
    carRaceGame->resize(180, 120);
    carRaceGame->handleSensorInput(50.0);
    waitForEvents(120);
    REQUIRE(carRaceGame->isRunning());
    carRaceGame->resize(640, 480);
    waitForEvents(120);
    REQUIRE(carRaceGame->isRunning());
    carRaceGame->resize(1920, 1080);
    REQUIRE(carRaceGame->isRunning());
    carRaceGame->resize(640, 480);
    carRaceGame->stop();
    carRaceGame->reset();
    REQUIRE(carRaceGame->livesRemaining() == 3);
    REQUIRE(carRaceGame->obstacleCount() == 0);

    // Three predictable obstacle lanes exercise the complete game-over path.
    std::unique_ptr<games::GameEngine> carRaceGameOver(games::createGame(QStringLiteral("car_race")));
    auto* carRaceGameOverInstance = dynamic_cast<games::CarRaceGame*>(carRaceGameOver.get());
    REQUIRE(carRaceGameOverInstance != nullptr);
    carRaceGameOverInstance->resize(640, 480);
    carRaceGameOverInstance->start();
    carRaceGameOverInstance->handleSensorInput(50.0); // First obstacle: middle lane.
    REQUIRE(waitForCondition([&] {
        carRaceGameOverInstance->handleSensorInput(50.0);
        return carRaceGameOverInstance->livesRemaining() < 3 ||
               !carRaceGameOverInstance->isRunning();
    }, 5000));
    REQUIRE(carRaceGameOverInstance->livesRemaining() == 2);
    carRaceGameOverInstance->handleSensorInput(0.0); // Second obstacle: left lane.
    REQUIRE(waitForCondition([&] {
        carRaceGameOverInstance->handleSensorInput(0.0);
        return carRaceGameOverInstance->livesRemaining() < 2 ||
               !carRaceGameOverInstance->isRunning();
    }, 5000));
    REQUIRE(carRaceGameOverInstance->livesRemaining() == 1);
    // Allow the collision-protection window to expire before exposing the next lane.
    REQUIRE(waitForCondition([&] {
        carRaceGameOverInstance->handleSensorInput(0.0);
        return carRaceGameOverInstance->collisionProtectionRemaining() <= 0.0;
    }, 2500));
    QThread::msleep(20);
    carRaceGameOverInstance->handleSensorInput(90.0); // Third obstacle: right lane.
    QThread::msleep(20);
    carRaceGameOverInstance->handleSensorInput(90.0); // Cross the lane hysteresis from centre to right.
    REQUIRE(waitForCondition([&] {
        carRaceGameOverInstance->handleSensorInput(90.0);
        return carRaceGameOverInstance->livesRemaining() == 0 ||
               !carRaceGameOverInstance->isRunning();
    }, 5000));
    REQUIRE(carRaceGameOverInstance->livesRemaining() == 0);
    REQUIRE(!carRaceGameOverInstance->isRunning());

    std::unique_ptr<games::GameEngine> scorched(games::createGame(QStringLiteral("scorched_earth")));
    auto* scorchedGame = dynamic_cast<games::ScorchedEarthGame*>(scorched.get());
    REQUIRE(scorchedGame != nullptr);
    scorchedGame->resize(640, 480);
    scorchedGame->start();
    REQUIRE(scorchedGame->playerHealth() == 100);
    REQUIRE(scorchedGame->enemyHealth() == 100);
    REQUIRE(scorchedGame->currentRound() == 1);
    REQUIRE(scorchedGame->terrainPointCount() > 1);
    scorchedGame->handleSensorInput(40.0); // The trajectory enters the enemy tank's expanded collision bounds.
    QKeyEvent artilleryFire(QEvent::KeyPress, Qt::Key_Space, Qt::NoModifier);
    QApplication::sendEvent(scorchedGame, &artilleryFire); // Must not trigger a manual shot.
    const auto refreshArtillerySensor = [scorchedGame](int milliseconds) {
        for (int elapsed = 0; elapsed < milliseconds; elapsed += 100) {
            scorchedGame->handleSensorInput(40.0);
            waitForEvents(100);
        }
    };
    refreshArtillerySensor(350);
    REQUIRE(scorchedGame->activeProjectileCount() == 0);
    refreshArtillerySensor(4150); // Fresh signal, 2 s countdown and complete ballistic flight.
    REQUIRE(scorchedGame->isRunning());
    REQUIRE(scorchedGame->enemyHealth() < 100); // A real tank hit must apply damage.
    REQUIRE(scorchedGame->playerHealth() > 0);
    REQUIRE(scorchedGame->currentRound() == 1);
    scorchedGame->resize(180, 120);
    waitForEvents(80);
    REQUIRE(scorchedGame->isRunning());
    scorchedGame->resize(640, 480);
    waitForEvents(80);
    REQUIRE(scorchedGame->isRunning());
    scorchedGame->resize(1920, 1080);
    REQUIRE(scorchedGame->isRunning());
    scorchedGame->resize(640, 480);
    scorchedGame->stop();
    scorchedGame->reset();
    REQUIRE(scorchedGame->playerHealth() == 100);
    REQUIRE(scorchedGame->enemyHealth() == 100);
    REQUIRE(scorchedGame->currentRound() == 1);

    std::unique_ptr<games::GameEngine> legacyScoredEarth(
        games::createGame(QStringLiteral("scored_earth")));
    REQUIRE(dynamic_cast<games::ScorchedEarthGame*>(legacyScoredEarth.get()) != nullptr);

    // Public reset must be safe before a widget receives its final size.
    std::unique_ptr<games::GameEngine> marioReset(games::createGame(QStringLiteral("mario")));
    REQUIRE(marioReset != nullptr);
    marioReset->reset();
    REQUIRE(!marioReset->isRunning());
    marioReset->resize(640, 480);
    marioReset->show();
    QApplication::processEvents();
    marioReset->start();
    REQUIRE(marioReset->isRunning());
    marioReset->resize(180, 120);
    waitForEvents(80);
    REQUIRE(marioReset->isRunning()); // Active player and obstacles survive a compact resize.
    marioReset->resize(640, 480);
    waitForEvents(80);
    REQUIRE(marioReset->isRunning());
    marioReset->resize(1920, 1080);
    REQUIRE(marioReset->isRunning());
    marioReset->resize(640, 480);
    marioReset->reset();
    REQUIRE(!marioReset->isRunning());
    marioReset->start();
    REQUIRE(marioReset->isRunning());
    marioReset->stop();

    // Precision Crane uses one continuous force channel and time-coded gestures.
    std::unique_ptr<games::GameEngine> craneBase(
        games::createGame(QStringLiteral("precision_crane")));
    auto* crane = dynamic_cast<games::PrecisionCraneGame*>(craneBase.get());
    REQUIRE(crane != nullptr);
    REQUIRE(crane->gameName().contains(QStringLiteral("Precision Crane")));
    REQUIRE(crane->obstacleCount() == 2);
    REQUIRE(crane->cargoMassKg() > 0.0);
    REQUIRE(crane->missionNumber() == 1);
    REQUIRE(crane->missionDeliveriesRemaining() == 3);
    REQUIRE(!crane->campaignCompleted());
    REQUIRE(crane->precisionSamples() == 0);
    REQUIRE(crane->lifetimeDeliveries() >= 0);
    REQUIRE(crane->lifetimePrecisionSamples() >= 0);
    REQUIRE(crane->lifetimeCollisions() >= 0);
    REQUIRE(crane->averagePrecision() == 0.0);
    crane->setDifficultyLevel(5);
    REQUIRE(crane->difficultyLevel() == 5);
    crane->setDifficultyLevel(0);
    REQUIRE(crane->difficultyLevel() == 1);
    crane->resize(640, 480);
    crane->start();
    REQUIRE(crane->isRunning());
    crane->resize(1920, 1080);
    REQUIRE(crane->isRunning());
    crane->resize(640, 480);
    REQUIRE(crane->controlAxis() == games::PrecisionCraneGame::HorizontalAxis);
    const double initialCarriage = crane->carriagePosition();
    for (int i = 0; i < 5; ++i) {
        crane->handleSensorInput(65.0);
        waitForEvents(35);
    }
    REQUIRE(crane->normalizedForce() > 0.60);
    REQUIRE(crane->carriagePosition() > initialCarriage);
    // A sustained high-force hold followed by release changes the active axis.
    for (int i = 0; i < 14; ++i) {
        crane->handleSensorInput(90.0);
        waitForEvents(80);
    }
    crane->handleSensorInput(0.0);
    waitForEvents(40);
    REQUIRE(crane->controlAxis() == games::PrecisionCraneGame::VerticalAxis);
    const double hookBefore = crane->hookPosition();
    for (int i = 0; i < 5; ++i) {
        crane->handleSensorInput(65.0);
        waitForEvents(35);
    }
    REQUIRE(crane->hookPosition() > hookBefore);
    crane->handleSensorInput(std::numeric_limits<double>::quiet_NaN());
    crane->handleSensorInput(std::numeric_limits<double>::infinity());
    REQUIRE(crane->isRunning());
    crane->resize(180, 120);
    waitForEvents(60);
    REQUIRE(crane->isRunning());
    crane->resize(640, 480);
    waitForEvents(60);
    REQUIRE(crane->isRunning());
    crane->stop();
    REQUIRE(!crane->isRunning());

    // Sensor loss is fail-closed: movement and pending gestures stop until a valid
    // fresh sample arrives. Invalid samples must not refresh the watchdog.
    std::unique_ptr<games::GameEngine> craneSafetyBase(
        games::createGame(QStringLiteral("precision_crane")));
    auto* craneSafety = dynamic_cast<games::PrecisionCraneGame*>(craneSafetyBase.get());
    REQUIRE(craneSafety != nullptr);
    craneSafety->resize(640, 480);
    craneSafety->start();
    craneSafety->handleSensorInput(65.0);
    waitForEvents(120);
    const double positionBeforeTimeout = craneSafety->carriagePosition();
    REQUIRE(craneSafety->hasFreshSignal());
    REQUIRE(!craneSafety->gestureActive());
    waitForEvents(420);
    REQUIRE(!craneSafety->hasFreshSignal());
    REQUIRE(craneSafety->normalizedForce() == 0.0);
    const double positionAtTimeout = craneSafety->carriagePosition();
    REQUIRE(positionAtTimeout >= positionBeforeTimeout);
    craneSafety->handleSensorInput(std::numeric_limits<double>::quiet_NaN());
    craneSafety->handleSensorInput(std::numeric_limits<double>::infinity());
    waitForEvents(120);
    REQUIRE(!craneSafety->hasFreshSignal());
    REQUIRE(std::abs(craneSafety->carriagePosition() - positionAtTimeout) < 0.001);
    craneSafety->handleSensorInput(65.0);
    waitForEvents(80);
    REQUIRE(!craneSafety->hasFreshSignal());
    REQUIRE(std::abs(craneSafety->carriagePosition()-positionAtTimeout)<0.001);
    REQUIRE(!craneSafety->gestureActive());
    craneSafety->handleSensorInput(0.0);
    REQUIRE(craneSafety->hasFreshSignal());
    craneSafety->handleSensorInput(65.0);
    waitForEvents(80);
    REQUIRE(craneSafety->carriagePosition() > positionAtTimeout);
    craneSafety->stop();

    // A high-force gesture abandoned by a sensor timeout must be cancelled.
    // A later release sample must not execute the stale gesture.
    std::unique_ptr<games::GameEngine> craneStaleGestureBase(
        games::createGame(QStringLiteral("precision_crane")));
    auto* craneStaleGesture = dynamic_cast<games::PrecisionCraneGame*>(craneStaleGestureBase.get());
    REQUIRE(craneStaleGesture != nullptr);
    craneStaleGesture->resize(640, 480);
    craneStaleGesture->start();
    craneStaleGesture->handleSensorInput(90.0);
    waitForEvents(160);
    REQUIRE(craneStaleGesture->gestureActive());
    waitForEvents(420); // Exceed the 350 ms input freshness limit.
    REQUIRE(!craneStaleGesture->hasFreshSignal());
    REQUIRE(!craneStaleGesture->gestureActive());
    craneStaleGesture->handleSensorInput(0.0);
    waitForEvents(60);
    REQUIRE(craneStaleGesture->controlAxis() == games::PrecisionCraneGame::HorizontalAxis);
    REQUIRE(!craneStaleGesture->loadAttached());
    craneStaleGesture->stop();

    // A sub-minimum pulse is ignored; a valid short pulse grips only when a valid short pulse grips only when
    // the single-sensor-controlled hook is aligned with the cargo.
    std::unique_ptr<games::GameEngine> craneGestureBase(
        games::createGame(QStringLiteral("precision_crane")));
    auto* craneGesture = dynamic_cast<games::PrecisionCraneGame*>(craneGestureBase.get());
    REQUIRE(craneGesture != nullptr);
    craneGesture->resize(640, 480);
    craneGesture->start();
    const auto driveGestureCrane = [craneGesture](double force, int milliseconds) {
        for (int elapsed = 0; elapsed < milliseconds; elapsed += 80) {
            craneGesture->handleSensorInput(force);
            waitForEvents(80);
        }
    };
    driveGestureCrane(25.43, 1200); // Align trolley with the first cargo.
    driveGestureCrane(90.0, 1120);  // Select vertical axis.
    craneGesture->handleSensorInput(0.0);
    waitForEvents(40);
    REQUIRE(craneGesture->controlAxis() == games::PrecisionCraneGame::VerticalAxis);
    driveGestureCrane(65.0, 1120); // Lower hook to cargo height.
    craneGesture->handleSensorInput(90.0);
    waitForEvents(80);             // Deliberately shorter than 0.15 s.
    craneGesture->handleSensorInput(0.0);
    waitForEvents(40);
    REQUIRE(!craneGesture->loadAttached());
    craneGesture->handleSensorInput(90.0);
    waitForEvents(260);
    REQUIRE(craneGesture->gestureActive());
    craneGesture->handleSensorInput(0.0);
    waitForEvents(40);
    REQUIRE(craneGesture->loadAttached());
    craneGesture->stop();

    // End-to-end single-sensor delivery: align, lower, grip, transfer, lower and release.
    std::unique_ptr<games::GameEngine> craneDeliveryBase(
        games::createGame(QStringLiteral("precision_crane")));
    auto* craneDelivery = dynamic_cast<games::PrecisionCraneGame*>(craneDeliveryBase.get());
    REQUIRE(craneDelivery != nullptr);
    craneDelivery->resize(640, 480);
    craneDelivery->start();
    const auto driveCrane = [craneDelivery](double force, int milliseconds) {
        for (int elapsed = 0; elapsed < milliseconds; elapsed += 80) {
            craneDelivery->handleSensorInput(force);
            waitForEvents(80);
        }
    };
    driveCrane(25.43, 1200); // Align trolley with the first cargo.
    driveCrane(90.0, 1120);   // Long gesture selects vertical axis.
    craneDelivery->handleSensorInput(0.0);
    waitForEvents(40);
    REQUIRE(craneDelivery->controlAxis() == games::PrecisionCraneGame::VerticalAxis);
    driveCrane(70.0, 1120);  // Lower the hook fully to the cargo pickup height.
    driveCrane(90.0, 320);   // Short gesture grips the cargo.
    craneDelivery->handleSensorInput(0.0);
    waitForEvents(40);
    REQUIRE(craneDelivery->loadAttached());
    driveCrane(90.0, 1120);  // Long gesture selects horizontal axis.
    craneDelivery->handleSensorInput(0.0);
    waitForEvents(40);
    REQUIRE(craneDelivery->controlAxis() == games::PrecisionCraneGame::HorizontalAxis);
    driveCrane(60.10, 1200); // Move above the delivery bay.
    driveCrane(90.0, 1120);  // Return to vertical control.
    craneDelivery->handleSensorInput(0.0);
    waitForEvents(40);
    REQUIRE(craneDelivery->controlAxis() == games::PrecisionCraneGame::VerticalAxis);
    driveCrane(70.0, 1120);  // Lower the cargo fully into the delivery bay.
    driveCrane(90.0, 320);   // Release the load.
    craneDelivery->handleSensorInput(0.0);
    waitForEvents(80);
    REQUIRE(craneDelivery->deliveredLoads() == 1);
    REQUIRE(craneDelivery->cargoType() == games::PrecisionCraneGame::StandardCargo);
    REQUIRE(craneDelivery->missionDeliveriesRemaining() == 2);
    REQUIRE(craneDelivery->precisionSamples() == 1);
    REQUIRE(craneDelivery->averagePrecision() > 0.0);
    REQUIRE(craneDelivery->lastPrecisionBonus() > 0);
    REQUIRE(craneDelivery->getScore() >= 110 + craneDelivery->lastPrecisionBonus());
    REQUIRE(craneDelivery->bestScore() >= craneDelivery->getScore());

    // Repeat two complete deliveries to verify the light -> standard -> heavy
    // cargo rotation. Compute sensor values from the documented 18–70% axis map.
    const auto forceForHorizontalPosition = [](double normalizedX) {
        const double left = 640.0 * 0.08;
        const double right = 640.0 * 0.92;
        const double control = (normalizedX * 640.0 - left) / (right - left);
        return 100.0 * (0.18 + qBound(0.0, control, 1.0) * 0.52);
    };
    const auto deliverNextCargo = [&](double cargoX, double targetX) {
        driveCrane(forceForHorizontalPosition(cargoX), 1200);
        driveCrane(90.0, 1120);
        craneDelivery->handleSensorInput(0.0);
        waitForEvents(40);
        REQUIRE(craneDelivery->controlAxis() == games::PrecisionCraneGame::VerticalAxis);
        driveCrane(70.0, 1120);
        driveCrane(90.0, 320);
        craneDelivery->handleSensorInput(0.0);
        waitForEvents(40);
        REQUIRE(craneDelivery->loadAttached());
        driveCrane(90.0, 1120);
        craneDelivery->handleSensorInput(0.0);
        waitForEvents(40);
        REQUIRE(craneDelivery->controlAxis() == games::PrecisionCraneGame::HorizontalAxis);
        driveCrane(forceForHorizontalPosition(targetX), 1200);
        driveCrane(90.0, 1120);
        craneDelivery->handleSensorInput(0.0);
        waitForEvents(40);
        REQUIRE(craneDelivery->controlAxis() == games::PrecisionCraneGame::VerticalAxis);
        driveCrane(70.0, 1120);
        driveCrane(90.0, 320);
        craneDelivery->handleSensorInput(0.0);
        waitForEvents(80);
    };

    deliverNextCargo(0.33, 0.64);
    REQUIRE(craneDelivery->deliveredLoads() == 2);
    REQUIRE(craneDelivery->cargoType() == games::PrecisionCraneGame::HeavyCargo);
    REQUIRE(craneDelivery->cargoMassKg() > 1.5);
    REQUIRE(craneDelivery->missionDeliveriesRemaining() == 1);

    deliverNextCargo(0.46, 0.52);
    REQUIRE(craneDelivery->deliveredLoads() == 3);
    REQUIRE(craneDelivery->cargoType() == games::PrecisionCraneGame::LightCargo);
    REQUIRE(craneDelivery->cargoMassKg() < 0.7);
    REQUIRE(craneDelivery->missionNumber() == 2);
    REQUIRE(craneDelivery->missionDeliveriesRemaining() == 3);
    REQUIRE(craneDelivery->precisionSamples() == 3);
    craneDelivery->stop();

    // Deterministic collision regression: place the suspended cargo at the
    // first container's analytically known position at a non-zero time.
    QTemporaryDir collisionRecords;
    REQUIRE(collisionRecords.isValid());
    {
        games::PrecisionCraneGame collisionGame(
            nullptr, collisionRecords.filePath(QStringLiteral("records.json")));
        collisionGame.resize(640, 480);
        collisionGame.start();
        const double obstacleStartX =
            games::PrecisionCraneGameTestAccess::firstObstacleXAt(collisionGame, 0.0);
        const double obstaclePeakX =
            games::PrecisionCraneGameTestAccess::firstObstacleXAt(
                collisionGame, 1.5707963267948966 / 0.42);
        REQUIRE(obstaclePeakX > obstacleStartX + 100.0);
        REQUIRE(games::PrecisionCraneGameTestAccess::collideWithFirstObstacle(collisionGame));
        REQUIRE(collisionGame.collisionCount() == 1);
        REQUIRE(collisionGame.lifetimeCollisions() == 1);
        REQUIRE(collisionGame.mistakesRemaining() == 2);
        REQUIRE(!collisionGame.loadAttached());
        REQUIRE(collisionGame.deliveredLoads() == 0);
        collisionGame.stop();
    }
    {
        games::PrecisionCraneGame collisionRestored(
            nullptr, collisionRecords.filePath(QStringLiteral("records.json")));
        collisionRestored.resize(640, 480);
        collisionRestored.start();
        REQUIRE(collisionRestored.lifetimeCollisions() == 1);
        collisionRestored.stop();
    }

    // Exercise all 15 campaign deliveries without wall-clock sleeps. The
    // test positions the load in a physically valid target pose and invokes
    // the same production delivery transition used by the short gesture.
    QTemporaryDir campaignRecords;
    REQUIRE(campaignRecords.isValid());
    const QString campaignPath = campaignRecords.filePath(QStringLiteral("precision_crane_records.json"));
    int completedMissions = 0;
    {
        games::PrecisionCraneGame campaign(nullptr, campaignPath);
        campaign.resize(640, 480);
        campaign.start();
        REQUIRE(campaign.missionNumber() == 1);
        for (int delivery = 1; delivery <= 15; ++delivery) {
            const int missionBefore = campaign.missionNumber();
            games::PrecisionCraneGameTestAccess::deliverAtTarget(campaign);
            REQUIRE(campaign.deliveredLoads() == delivery);
            REQUIRE(campaign.precisionSamples() == delivery);
            REQUIRE(campaign.lifetimeDeliveries() == delivery);
            if (delivery % 3 == 0 && delivery < 15) {
                REQUIRE(campaign.missionNumber() == missionBefore + 1);
                ++completedMissions;
            }
            if (delivery < 15) {
                REQUIRE(campaign.isRunning());
                REQUIRE(campaign.missionDeliveriesRemaining() ==
                        (delivery % 3 == 0 ? 3 : 3 - (delivery % 3)));
            }
        }
        REQUIRE(completedMissions == 4);
        REQUIRE(campaign.campaignCompleted());
        REQUIRE(campaign.deliveredLoads() == 15);
        REQUIRE(campaign.missionNumber() == 5);
        REQUIRE(campaign.missionDeliveriesRemaining() == 0);
        REQUIRE(!campaign.isRunning());
        REQUIRE(campaign.lifetimePrecisionSamples() == 15);
        REQUIRE(campaign.bestScore() == campaign.getScore());
    }
    {
        QFile persisted(campaignPath);
        REQUIRE(persisted.open(QIODevice::ReadOnly));
        const QJsonDocument document = QJsonDocument::fromJson(persisted.readAll());
        REQUIRE(document.isObject());
        const QJsonObject record = document.object();
        REQUIRE(record.value(QStringLiteral("totalDeliveries")).toInt() == 15);
        REQUIRE(record.value(QStringLiteral("precisionSamples")).toInt() == 15);
        REQUIRE(record.value(QStringLiteral("bestScore")).toInt() > 0);
        REQUIRE(record.value(QStringLiteral("averagePrecision")).toDouble() > 0.0);
    }

    // A new game instance simulates an application restart and must restore
    // cumulative counters and best score from the same atomically-written file.
    {
        games::PrecisionCraneGame restored(nullptr, campaignPath);
        restored.resize(640, 480);
        restored.start();
        REQUIRE(restored.lifetimeDeliveries() == 15);
        REQUIRE(restored.lifetimePrecisionSamples() == 15);
        REQUIRE(restored.lifetimeCollisions() == 0);
        REQUIRE(restored.bestScore() > 0);
        REQUIRE(!restored.campaignCompleted());
        REQUIRE(restored.deliveredLoads() == 0);
        REQUIRE(restored.missionNumber() == 1);
        restored.stop();
    }

    // Rhythm Force is a one-sensor rhythm game. Timing and peak force are
    // evaluated from short force pulses; no keyboard or second input is used.
    std::unique_ptr<games::GameEngine> rhythmBase(
        games::createGame(QStringLiteral("rhythm_force")));
    auto* rhythm = dynamic_cast<games::RhythmForceGame*>(rhythmBase.get());
    REQUIRE(rhythm != nullptr);
    rhythm->resize(640, 480);
    rhythm->setDifficultyLevel(1);
    REQUIRE(rhythm->beatsPerMinute() == 60);
    rhythm->start();
    rhythm->resize(1920, 1080);
    REQUIRE(rhythm->isRunning());
    rhythm->resize(640, 480);
    REQUIRE(rhythm->nextBeatNumber() == 1);
    REQUIRE(!rhythm->hasFreshSignal());
    games::RhythmForceGameTestAccess::emitPulse(
        *rhythm, 1.0, 0.12,
        games::RhythmForceGameTestAccess::targetForce(*rhythm, 1));
    REQUIRE(rhythm->hitCount() == 1);
    REQUIRE(rhythm->perfectCount() == 1);
    REQUIRE(rhythm->lastHitGrade() == games::RhythmForceGame::Perfect);
    REQUIRE(rhythm->nextBeatNumber() == 2);
    REQUIRE(rhythm->combo() == 1);
    REQUIRE(rhythm->getScore() >= 100);
    REQUIRE(rhythm->accuracyPercent() == 100.0);
    REQUIRE(rhythm->hasAchievement(QStringLiteral("first_hit")));
    REQUIRE(rhythm->hasAchievement(QStringLiteral("first_perfect")));
    REQUIRE(rhythm->unlockedAchievementsCount() >= 2);
    const double visualClockBeforeSignal = rhythm->visualTimeSeconds();
    games::RhythmForceGameTestAccess::advance(*rhythm, 0.05);
    REQUIRE(rhythm->visualTimeSeconds() > visualClockBeforeSignal);

    const double secondBeat = games::RhythmForceGameTestAccess::beatTime(*rhythm, 2);
    games::RhythmForceGameTestAccess::emitPulse(
        *rhythm, secondBeat + 0.10, 0.12,
        games::RhythmForceGameTestAccess::targetForce(*rhythm, 2));
    REQUIRE(rhythm->hitCount() == 2);
    REQUIRE(rhythm->lastHitGrade() == games::RhythmForceGame::Good);
    REQUIRE(rhythm->combo() == 2);
    REQUIRE(rhythm->bestCombo() == 2);
    REQUIRE(rhythm->lastTimingOffsetMs() > 90.0);
    REQUIRE(rhythm->lastTimingOffsetMs() < 110.0);

    // A pulse that starts inside the note window may finish after the visual
    // timing window. Its pending note must not expire before release.
    const double thirdBeat = games::RhythmForceGameTestAccess::beatTime(*rhythm, 3);
    games::RhythmForceGameTestAccess::beginPulse(
        *rhythm, thirdBeat,
        games::RhythmForceGameTestAccess::targetForce(*rhythm, 3));
    games::RhythmForceGameTestAccess::advance(*rhythm, 0.10);
    games::RhythmForceGameTestAccess::advance(*rhythm, 0.10);
    games::RhythmForceGameTestAccess::advance(*rhythm, 0.10);
    REQUIRE(rhythm->missCount() == 0);
    REQUIRE(rhythm->nextBeatNumber() == 3);
    games::RhythmForceGameTestAccess::releasePulse(*rhythm);
    REQUIRE(rhythm->hitCount() == 3);
    REQUIRE(rhythm->nextBeatNumber() == 4);

    // Too-short pulses are rejected exactly once and consume the active note.
    const double fourthBeat = games::RhythmForceGameTestAccess::beatTime(*rhythm, 4);
    games::RhythmForceGameTestAccess::emitPulse(
        *rhythm, fourthBeat, 0.02,
        games::RhythmForceGameTestAccess::targetForce(*rhythm, 4));
    REQUIRE(rhythm->missCount() == 1);
    REQUIRE(rhythm->combo() == 0);
    REQUIRE(rhythm->nextBeatNumber() == 5);
    const double fifthBeat = games::RhythmForceGameTestAccess::beatTime(*rhythm, 5);
    games::RhythmForceGameTestAccess::setClock(
        *rhythm, fifthBeat + 0.30);
    games::RhythmForceGameTestAccess::advance(*rhythm, 0.01);
    REQUIRE(rhythm->missCount() == 2);
    REQUIRE(rhythm->nextBeatNumber() == 6);
    REQUIRE(games::RhythmForceGameTestAccess::status(*rhythm).contains(QStringLiteral("Pominięty takt 5")));
    REQUIRE(rhythm->accuracyPercent() > 0.0);
    rhythm->setDifficultyLevel(99);
    REQUIRE(rhythm->difficultyLevel() == 5);
    REQUIRE(rhythm->beatsPerMinute() == 92);
    rhythm->setDifficultyLevel(0);
    REQUIRE(rhythm->difficultyLevel() == 1);
    rhythm->stop();

    // BF-144: a sustained pulse expires using the existing duration limit.
    games::RhythmForceGame longRhythm;
    longRhythm.resize(640,480); longRhythm.start();
    games::RhythmForceGameTestAccess::beginPulse(longRhythm,1.0,70.0);
    for(int i=0;i<9;++i){longRhythm.handleSensorInput(70.0);games::RhythmForceGameTestAccess::advance(longRhythm,0.1);}
    REQUIRE(!longRhythm.pulseActive());
    REQUIRE(longRhythm.nextBeatNumber()>1 && longRhythm.missCount()>=1);
    longRhythm.handleSensorInput(70.0);
    REQUIRE(!longRhythm.pulseActive());
    longRhythm.handleSensorInput(0.0);longRhythm.handleSensorInput(70.0);
    REQUIRE(longRhythm.pulseActive());longRhythm.stop();

    // Signal loss cancels an in-progress pulse and freezes the chart. A high
    // reconnecting sample is ignored until a neutral sample rearms the input.
    std::unique_ptr<games::RhythmForceGame> rhythmSafety(new games::RhythmForceGame);
    rhythmSafety->resize(640, 480);
    rhythmSafety->start();
    rhythmSafety->handleSensorInput(90.0);
    games::RhythmForceGameTestAccess::advance(*rhythmSafety, 0.10);
    REQUIRE(!rhythmSafety->hasFreshSignal());
    REQUIRE(std::abs(rhythmSafety->songTimeSeconds()) < 0.001);
    rhythmSafety->handleSensorInput(0.0);
    rhythmSafety->handleSensorInput(68.0);
    REQUIRE(rhythmSafety->pulseActive());
    QThread::msleep(400);
    games::RhythmForceGameTestAccess::advance(*rhythmSafety, 0.01);
    REQUIRE(!rhythmSafety->hasFreshSignal());
    REQUIRE(!rhythmSafety->pulseActive());
    const double frozenRhythmTime = rhythmSafety->songTimeSeconds();
    const double visualTimeAtTimeout = rhythmSafety->visualTimeSeconds();
    games::RhythmForceGameTestAccess::advance(*rhythmSafety, 0.10);
    REQUIRE(std::abs(rhythmSafety->songTimeSeconds() - frozenRhythmTime) < 0.001);
    REQUIRE(rhythmSafety->visualTimeSeconds() > visualTimeAtTimeout);
    rhythmSafety->handleSensorInput(90.0);
    REQUIRE(!rhythmSafety->pulseActive());
    const int missesAtDisconnect = rhythmSafety->missCount();
    for (int step = 0; step < 20; ++step) {
        rhythmSafety->handleSensorInput(90.0);
        games::RhythmForceGameTestAccess::advance(*rhythmSafety, 0.10);
    }
    REQUIRE(!rhythmSafety->hasFreshSignal());
    REQUIRE(std::abs(rhythmSafety->songTimeSeconds() - frozenRhythmTime) < 0.001);
    REQUIRE(rhythmSafety->missCount() == missesAtDisconnect);
    rhythmSafety->handleSensorInput(0.0);
    REQUIRE(rhythmSafety->hasFreshSignal());
    games::RhythmForceGameTestAccess::advance(*rhythmSafety, 0.10);
    REQUIRE(rhythmSafety->songTimeSeconds() > frozenRhythmTime);
    rhythmSafety->handleSensorInput(70.0);
    REQUIRE(rhythmSafety->pulseActive());
    rhythmSafety->pause();
    REQUIRE(!rhythmSafety->pulseActive());
    rhythmSafety->resume();
    rhythmSafety->handleSensorInput(90.0);
    REQUIRE(!rhythmSafety->hasFreshSignal() && !rhythmSafety->pulseActive());
    rhythmSafety->handleSensorInput(0.0);
    REQUIRE(rhythmSafety->hasFreshSignal());
    rhythmSafety->stop();

    // Resolving beat 32 closes the finite round and stops the game cleanly.
    std::unique_ptr<games::RhythmForceGame> rhythmFinal(new games::RhythmForceGame);
    rhythmFinal->resize(640, 480);
    rhythmFinal->start();
    games::RhythmForceGameTestAccess::setFinalBeat(*rhythmFinal);
    const double finalBeat = games::RhythmForceGameTestAccess::beatTime(*rhythmFinal, 32);
    games::RhythmForceGameTestAccess::emitPulse(
        *rhythmFinal, finalBeat, 0.12,
        games::RhythmForceGameTestAccess::targetForce(*rhythmFinal, 32));
    REQUIRE(rhythmFinal->roundCompleted());
    REQUIRE(rhythmFinal->hitCount() == 1);
    REQUIRE(rhythmFinal->nextBeatNumber() == 33);
    REQUIRE(!rhythmFinal->isRunning());

    // A complete perfect campaign unlocks long-form achievements and persists
    // them across a game reset (the same storage used after application restart).
    std::unique_ptr<games::RhythmForceGame> rhythmAchievements(new games::RhythmForceGame);
    rhythmAchievements->resize(640, 480);
    rhythmAchievements->start();
    for (int beat = 1; beat <= rhythmAchievements->totalBeats(); ++beat) {
        games::RhythmForceGameTestAccess::emitPulse(
            *rhythmAchievements,
            games::RhythmForceGameTestAccess::beatTime(*rhythmAchievements, beat),
            0.12,
            games::RhythmForceGameTestAccess::targetForce(*rhythmAchievements, beat));
    }
    REQUIRE(rhythmAchievements->roundCompleted());
    REQUIRE(rhythmAchievements->hitCount() == 32);
    REQUIRE(rhythmAchievements->missCount() == 0);
    REQUIRE(rhythmAchievements->perfectCount() == 32);
    REQUIRE(rhythmAchievements->hasAchievement(QStringLiteral("combo_8")));
    REQUIRE(rhythmAchievements->hasAchievement(QStringLiteral("flawless_round")));
    REQUIRE(rhythmAchievements->hasAchievement(QStringLiteral("perfect_16")));
    REQUIRE(rhythmAchievements->hasAchievement(QStringLiteral("accuracy_90")));
    REQUIRE(rhythmAchievements->personalBestScore() >= rhythmAchievements->getScore());
    REQUIRE(rhythmAchievements->personalBestAccuracy() >= 100.0);
    REQUIRE(rhythmAchievements->personalBestCombo() >= 32);
    const int savedPersonalBest = rhythmAchievements->personalBestScore();
    rhythmAchievements->reset();
    REQUIRE(rhythmAchievements->hasAchievement(QStringLiteral("flawless_round")));
    REQUIRE(rhythmAchievements->personalBestScore() == savedPersonalBest);

    // BF-097: perfect tracking must not promote before the full 12 s window.
    games::TanGame adaptiveTan;
    adaptiveTan.resize(640, 480);
    adaptiveTan.start();
    adaptiveTan.setAutomaticDifficulty(true);
    for (int step = 0; step < 119; ++step)
        games::TanGameTestAccess::perfectStep(adaptiveTan);
    REQUIRE(adaptiveTan.getDifficultyLevel() == 1);
    // Allow one extra step for floating-point rounding at 12 seconds.
    for (int step = 0; step < 2; ++step)
        games::TanGameTestAccess::perfectStep(adaptiveTan);
    REQUIRE(adaptiveTan.getDifficultyLevel() == 2);
    adaptiveTan.stop();
    // BF-099: rendering at a wrapped phase must take the short circular arc.
    REQUIRE(games::TanGameTestAccess::rendersShortArcAcrossWrap(adaptiveTan));

    REQUIRE(games::createGame(QStringLiteral("unknown-game")) == nullptr);
    return 0;
}
