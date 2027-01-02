#include "games/ArcadeArt.hpp"
#include "games/Crystal3D.hpp"
#include "games/SceneSprite.hpp"
#include "games/CarRaceGame.hpp"
#include "games/ForceInputSmoothing.hpp"
#include <QResizeEvent>
#include <QPainter>
#include <QFontMetrics>
#include <QFont>
#include <algorithm>
#include <cmath>

namespace games {
namespace {
constexpr double kRoadWidthRatio = 0.72;
constexpr double kBoostDuration = 1.8;
constexpr double kBoostCooldown = 5.0;
constexpr double kCollisionProtection = 1.1;
}

CarRaceGame::CarRaceGame(QWidget *parent)
    : GameEngine(parent)
    , m_force(0.5)
    , m_inputAge(1.0)
    , m_spawnTimer(0.0)
    , m_spawnInterval(1.25)
    , m_roadSpeed(race::speed(0.0))
    , m_distance(0.0)
    , m_boostTimer(0.0)
    , m_boostCooldown(0.0)
    , m_boostGestureSeconds(0.0)
    , m_collisionTimer(0.0)
    , m_scoreDistanceAccumulator(0.0)
    , m_animationTime(0.0)
    , m_visualLane(1.0)
    , m_cameraShakeTimer(0.0)
    , m_passStreak(0)
    , m_collectiblesCollected(0)
    , m_lane(1)
    , m_boostGestureLane(1)
    , m_lives(3)
    , m_spawnCount(0)
    , m_boostGestureActive(false)
{
    enableGlPresentation();
    setFocusPolicy(Qt::NoFocus);
    connect(this, &GameEngine::gamePaused, this, &CarRaceGame::invalidateSignal);
}

QString CarRaceGame::gameName() const
{
    return QStringLiteral("Car Race Force Trainer");
}

void CarRaceGame::initialize()
{
    m_obstacles.clear();
    m_force = 0.5;
    m_inputAge = 1.0;
    m_inputClock.invalidate();
    m_spawnTimer = 0.0;
    m_spawnInterval = 1.25;
    m_roadSpeed = race::speed(0.0);
    m_distance = 0.0;
    m_boostTimer = 0.0;
    m_boostCooldown = 0.0;
    m_boostGestureSeconds = 0.0;
    m_boostGestureLane = 1;
    m_boostNeedsRelease = false;
    m_boostGestureActive = false;
    m_collisionTimer = 0.0;
    m_scoreDistanceAccumulator = 0.0;
    m_animationTime = 0.0;
    m_visualLane = 1.0;
    m_cameraShakeTimer = 0.0;
    m_deliveryTimer = 0;
    m_deliveryBonus = 0;
    m_cleanDeliveries = 0;
    m_bestStreak = 0;
    m_legDamaged = false;
    m_passStreak = 0;
    m_collectiblesCollected = 0;
    m_lane = 1;
    m_lives = 3;
    m_spawnCount = 0;
    setScore(0);
    m_player = QRectF(0.0, height() - 105.0, 38.0, 66.0);
    setLane(m_lane);
    m_previousPlayer = m_player;
    m_previousObstacles = m_obstacles;
    m_previousDistance = m_distance;
    m_previousVisualLane = m_visualLane;
}

void CarRaceGame::resizeEvent(QResizeEvent* event)
{
    const QSize oldSize = event->oldSize();
    const QSize newSize = event->size();
    if (oldSize.width() > 0 && oldSize.height() > 0 &&
        newSize.width() > 0 && newSize.height() > 0) {
        const double scaleX = static_cast<double>(newSize.width()) / oldSize.width();
        const double scaleY = static_cast<double>(newSize.height()) / oldSize.height();
        for (Obstacle& obstacle : m_obstacles) {
            obstacle.rect = QRectF(obstacle.rect.x() * scaleX,
                                   obstacle.rect.y() * scaleY,
                                   obstacle.rect.width() * scaleX,
                                   obstacle.rect.height() * scaleY);
        }
    }
    GameEngine::resizeEvent(event);
    if (width() > 0 && height() > 0)
        setLane(m_lane);
    m_previousPlayer = m_player;
    m_previousObstacles = m_obstacles;
    m_previousDistance = m_distance;
    m_previousVisualLane = m_visualLane;
}

QRectF CarRaceGame::laneRect(int lane, double top, double objectWidth, double objectHeight) const
{
    const double roadWidth = qMax(0.0, width() * kRoadWidthRatio);
    const double roadLeft = (width() - roadWidth) / 2.0;
    const double laneWidth = roadWidth / 3.0;
    return QRectF(roadLeft + laneWidth * lane + (laneWidth - objectWidth) / 2.0,
                  top, objectWidth, objectHeight);
}

void CarRaceGame::setLane(int lane)
{
    m_lane = qBound(0, lane, 2);
    const double roadWidth = qMax(0.0, width() * kRoadWidthRatio);
    const double laneWidth = roadWidth / 3.0;
    const double scaleX = qMax(0.5, width() / 640.0);
    const double scaleY = qMax(0.5, height() / 480.0);
    const double playerWidth = qMin(laneWidth * 0.66, 42.0 * scaleX);
    const double playerHeight = qMin(height() * 0.18, 68.0 * scaleY);
    m_player.setSize(QSizeF(playerWidth, playerHeight));
    m_player.moveTop(qBound(0.0, static_cast<double>(height()) - playerHeight - qMax(24.0 * scaleY, race::footerHeight(height()) + 14.0),
                            qMax(0.0, static_cast<double>(height()) - playerHeight)));
    m_player.moveLeft(laneRect(0, m_player.top(), playerWidth, playerHeight).left() + laneWidth * m_visualLane);
}

void CarRaceGame::invalidateSignal()
{
    // A held pedal after a pause or dropout is steering, not a fresh boost.
    if (m_inputClock.isValid()) m_boostNeedsRelease = true;
    m_inputClock.invalidate();
    m_inputAge = 1.0;
    if (m_boostGestureActive) {
        m_boostGestureActive = false;
        m_boostGestureSeconds = 0.0;
        setLane(m_boostGestureLane);
    }
}

bool CarRaceGame::handleInput(double value)
{
    if (!isRunning() || isPaused() || !std::isfinite(value))
        return false;

    const double force = qBound(0.0, value, 100.0);
    if (m_inputClock.isValid() && m_inputClock.elapsed() > 350) invalidateSignal();
    const double sampleInterval = m_inputClock.isValid()
        ? m_inputClock.nsecsElapsed()/1.0e9 : nominalForceSampleSeconds();
    m_inputClock.start();
    m_inputAge = 0.0;
    // A short high-force hold followed by neutral release activates the boost.
    // The car stays in its current lane throughout the gesture.
    if (force <= 60.0) m_boostNeedsRelease = false;
    if (force >= 95.0 && m_boostCooldown > 0.0) m_boostNeedsRelease = true;
    if (m_boostGestureActive && gestureSeconds(m_boostGestureSeconds) > 1.2 + 1e-9) {
        m_boostGestureActive = false;
        m_boostGestureSeconds = 0.0;
        m_boostNeedsRelease = force > 60.0;
    }
    if (force >= 95.0 && m_boostCooldown <= 0.0 && !m_boostNeedsRelease) {
        if (!m_boostGestureActive) {
            beginGesture();
            m_boostGestureActive = true;
            m_boostGestureSeconds = 0.0;
            m_boostGestureLane = m_lane;
        }
        return true;
    }
    if (m_boostGestureActive) {
        if (force <= 60.0) {
            if (race::canRelease(gestureSeconds(m_boostGestureSeconds)))
                activateBoost();
            m_boostGestureActive = false;
            m_boostGestureSeconds = 0.0;
            setLane(m_boostGestureLane);
        }
        return true;
    }
    const double target = force / 100.0;
    // Low-pass filtering removes sensor jitter without making steering sluggish.
    m_force += (target - m_force) * forceSmoothingGain(0.65, sampleInterval);

    // Hysteresis keeps the car in its lane when the signal fluctuates near a boundary.
    const int next = race::steer(m_lane, m_force);
    if (next != m_lane) setLane(next);
    return true;
}

void CarRaceGame::activateBoost()
{
    if (m_boostCooldown <= 0.0 && isRunning() && !isPaused()) {
        m_boostTimer = kBoostDuration;
        m_boostCooldown = kBoostCooldown;
    }
}

void CarRaceGame::spawnObstacle()
{
    if (width() <= 0 || height() <= 0)
        return;

    // Deterministic three-lane cycle is reproducible in regression tests and
    // guarantees that successive traffic does not occupy the same lane.
    const int lane = race::trafficLane(m_spawnCount);
    ++m_spawnCount;

    const double roadWidth = width() * kRoadWidthRatio;
    const double laneWidth = roadWidth / 3.0;
    const double scaleX = qMax(0.5, width() / 640.0);
    const double scaleY = qMax(0.5, height() / 480.0);
    const double obstacleWidth = qMin(laneWidth * 0.66, 44.0 * scaleX);
    const double obstacleHeight = qMin(height() * 0.21, 70.0 * scaleY);
    Obstacle obstacle;
    obstacle.lane = lane;
    obstacle.id = m_spawnCount;
    obstacle.passed = false;
    obstacle.boostCell = (m_spawnCount % 5 == 0);
    obstacle.rect = laneRect(lane, -obstacleHeight - 6.0, obstacleWidth, obstacleHeight);
    m_obstacles.push_back(obstacle);
}

double CarRaceGame::trafficSecondsAhead() const
{
    const double speed = m_roadSpeed * qMax(0.5, height() / 480.0);
    if (speed <= 0.0) return -1.0;
    double nearest = -1.0;
    for (const auto& vehicle : m_obstacles) {
        if (vehicle.boostCell || vehicle.passed || vehicle.rect.isEmpty() ||
            vehicle.rect.right() <= m_player.left() || vehicle.rect.left() >= m_player.right())
            continue;
        const double seconds = (m_player.top() - vehicle.rect.bottom()) / speed;
        if (seconds < 0.0 || seconds > 1.0 || seconds < m_collisionTimer) continue;
        if (nearest < 0.0 || seconds < nearest) nearest = seconds;
    }
    return nearest;
}

void CarRaceGame::loseLife()
{
    if (m_collisionTimer > 0.0 || m_lives <= 0)
        return;

    m_legDamaged = true;
    --m_lives;
    m_collisionTimer = kCollisionProtection;
    if (m_lives <= 0) {
        refreshScene();
        finishSession(false);
    }
}

void CarRaceGame::update(double deltaTime)
{
    if (!isRunning() || isPaused() || !std::isfinite(deltaTime) || deltaTime <= 0.0)
        return;
    deltaTime = qMin(deltaTime, 0.1);

    m_previousPlayer = m_player;
    m_previousObstacles = m_obstacles;
    m_previousDistance = m_distance;
    m_previousVisualLane = m_visualLane;

    m_inputAge = m_inputClock.isValid() ? m_inputClock.nsecsElapsed() / 1.0e9 : 1.0;
    if (m_inputAge > 0.35) { invalidateSignal(); return; }
    m_animationTime += deltaTime;
    if (m_boostGestureActive) m_boostGestureSeconds += deltaTime;
    m_visualLane = race::ease(m_visualLane, m_lane, deltaTime);
    setLane(m_lane);
    m_cameraShakeTimer = qMax(0.0, m_cameraShakeTimer - deltaTime);
    m_boostTimer = qMax(0.0, m_boostTimer - deltaTime);
    m_boostCooldown = qMax(0.0, m_boostCooldown - deltaTime);
    m_collisionTimer = qMax(0.0, m_collisionTimer - deltaTime);

    const double scaleY = qMax(0.5, height() / 480.0);
    const double baseLogicalSpeed = race::speed(m_distance);
    const double logicalSpeed = baseLogicalSpeed * (m_boostTimer > 0.0 ? 1.35 : 1.0);
    m_roadSpeed = logicalSpeed;
    m_deliveryTimer = qMax(0.0, m_deliveryTimer - deltaTime);
    m_distance += logicalSpeed * deltaTime;
    // The step cap limits travel to 48.6 units, well below one leg.
    // Contacts resolved below belong to the newly entered leg.
    if (race::stage(m_previousDistance) != difficultyLevel()) {
        m_deliveryBonus = m_legDamaged ? 50 : 75;
        if (!m_legDamaged) ++m_cleanDeliveries;
        m_legDamaged = false;
        m_deliveryTimer = 2.4;
        addScore(m_deliveryBonus);
    }
    m_spawnInterval = qMax(0.95, 1.55 - m_distance / 20000.0);
    m_spawnTimer += deltaTime;
    if (m_spawnTimer >= m_spawnInterval) {
        m_spawnTimer -= m_spawnInterval;
        spawnObstacle();
    }

    m_scoreDistanceAccumulator += logicalSpeed * deltaTime;
    while (m_scoreDistanceAccumulator >= 250.0) {
        m_scoreDistanceAccumulator -= 250.0;
        addScore(1);
    }

    for (Obstacle& obstacle : m_obstacles) {
        obstacle.rect.translate(0.0, m_roadSpeed * scaleY * deltaTime);
        if (m_live.course && !obstacle.boostCell && !obstacle.passed) {
            const double direction = obstacle.lane == 2 ? -1.0 : 1.0;
            const double origin = laneRect(obstacle.lane, obstacle.rect.top(),
                                           obstacle.rect.width(), obstacle.rect.height()).left();
            obstacle.rect.moveLeft(origin + direction * surge() * width() * kRoadWidthRatio * 0.13);
        }
        if (obstacle.boostCell && !obstacle.passed && obstacle.rect.intersects(m_player)) {
            obstacle.passed = true;
            obstacle.rect = QRectF();
            ++m_collectiblesCollected;
            addScore(25);
            m_boostCooldown = qMax(0.0, m_boostCooldown - 2.0);
            continue;
        }
        if (!obstacle.passed && obstacle.rect.top() > m_player.bottom()) {
            obstacle.passed = true;
            if (!obstacle.boostCell) {
                ++m_passStreak;
                m_bestStreak = qMax(m_bestStreak, m_passStreak);
                addScore(5 + qMin(m_passStreak - 1, 5) * 2);
            }
        }
        if (!obstacle.boostCell && obstacle.rect.intersects(m_player)) {
            // Consume protected contacts once, without a pass reward or delayed hit.
            if (m_collisionTimer > 0.0) {
                obstacle.rect = QRectF();
                continue;
            }
            obstacle.rect = QRectF();
            m_passStreak = 0;
            m_cameraShakeTimer = 0.32;
            loseLife();
            if (!isRunning())
                return;
        }
    }

    m_obstacles.erase(std::remove_if(m_obstacles.begin(), m_obstacles.end(),
        [this](const Obstacle& obstacle) {
            return obstacle.rect.isEmpty() || obstacle.rect.top() > height() + 80.0;
        }), m_obstacles.end());
}

void CarRaceGame::paintEvent(QPaintEvent* event)
{
    if (isRunning() || m_lives > 0) {
        GameEngine::paintEvent(event);
        return;
    }
    // The base stopped view has no access to the completed route.
    QPainter painter(this);
    render(painter);
}

void CarRaceGame::render(QPainter& painter)
{
    renderInterpolated(painter, 1.0);
}

void CarRaceGame::renderInterpolated(QPainter& painter, double alpha)
{
    if (width() <= 0 || height() <= 0) return;
    alpha = race::frameAlpha(alpha);
    QRectF player = m_player;
    double displayDistance = m_distance;
    double displayLane = m_visualLane;
    if (alpha < 1.0) {
        player.moveTopLeft(blendPosition(m_previousPlayer.topLeft(), m_player.topLeft(), alpha));
        const auto frame = visual::interpolate(m_previousDistance, m_previousVisualLane,
                                                m_distance, m_visualLane, alpha, vectorWaves());
        displayDistance = frame.x;
        displayLane = frame.y;
    }
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, graphicsReduction() < 2);
    const double w = width(), h = height();
    const double roadWidth = w * kRoadWidthRatio;
    const double roadLeft = (w - roadWidth) / 2.0;
    const double laneWidth = roadWidth / 3.0;

    const int chapter = difficultyLevel();
    static const QColor skies[] = {{100,174,220}, {145,167,208}, {233,155,106}, {65,103,148}};
    static const QColor fields[] = {{55,132,72}, {73,123,81}, {148,112,62}, {43,92,83}};
    const int index = qMin(chapter - 1, 3);
    const double mix = race::dusk(displayDistance);
    const auto palette = [index, mix](const QColor* colors) {
        const QColor a = colors[index], b = colors[qMin(index + 1, 3)];
        return QColor(qRound(a.red() + mix * (b.red() - a.red())),
                      qRound(a.green() + mix * (b.green() - a.green())),
                      qRound(a.blue() + mix * (b.blue() - a.blue())));
    };
    const QColor sky = palette(skies), grass = palette(fields);
    painter.fillRect(QRectF(0, 0, w, h * 0.34 + 1), sky);
    if (graphicsReduction() == 0) {
        const QPointF sun(roadLeft * .5, h * .255);
        art::glow(painter, sun, roadLeft * .62, QColor(255, 207, 123, 194));
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(255, 241, 184));
        painter.drawEllipse(sun, h * .036, h * .036);
    }
    painter.fillRect(QRectF(0.0, h * 0.34, w, h * 0.66), grass);

    // Dalekie wzgórza i bliższa roślinność poruszają się z różną prędkością.
    const double farShift = std::fmod(displayDistance * 0.035, w * 0.42);
    painter.setPen(Qt::NoPen);
    painter.setBrush(chapter == 3 ? QColor(164, 111, 91) : QColor(91, 143, 157));
    for (int i = -1; i < 4; ++i) {
        const double x = i * w * 0.42 - farShift;
        const QPointF ridge[] = {
            {x - w * .16, h * .39}, {x + w * .04, h * .19}, {x + w * .20, h * .38},
            {x + w * .34, h * .22}, {x + w * .52, h * .40}, {x + w * .52, h * .52},
            {x - w * .16, h * .52}
        };
        painter.drawPolygon(ridge, 7);
    }
    const double nearShift = std::fmod(displayDistance * 0.11, w * 0.27);
    painter.setBrush(QColor(43, 112, 62));
    for (int i = -1; i < 6; ++i) {
        const double x = i * w * 0.27 - nearShift;
        painter.drawEllipse(QRectF(x, h * 0.31, w * 0.23, h * 0.20));
        painter.drawEllipse(QRectF(x + w * 0.11, h * 0.29, w * 0.19, h * 0.22));
    }

    painter.fillRect(QRectF(roadLeft - 12.0, 0.0, roadWidth + 24.0, h), QColor(40, 45, 48));
    painter.fillRect(QRectF(roadLeft, 0.0, roadWidth, h), QColor(42, 47, 55));
    painter.fillRect(QRectF(roadLeft - 6.0, 0.0, 6.0, h), QColor(226, 67, 57));
    painter.fillRect(QRectF(roadLeft + roadWidth, 0.0, 6.0, h), QColor(226, 67, 57));

    drawAtmosphere(painter,Atmosphere::Dust,rect(),QPointF(displayLane*.5,.5));
    const double markerOffset = std::fmod(displayDistance * 0.95, 72.0);
    painter.setBrush(QColor(235, 239, 224));
    for (double y = -72.0 + markerOffset; y < h + 72.0; y += 72.0) {
        const double depth = race::depth(y, h, 72.0);
        const double size = 3.0 + depth * 7.0;
        painter.drawRoundedRect(QRectF(roadLeft - 15.0 - size, y, size, size * 2.6), 1.5, 1.5);
        painter.drawRoundedRect(QRectF(roadLeft + roadWidth + 15.0, y, size, size * 2.6), 1.5, 1.5);
    }

    // Linie pasów, drzewa i znaczniki pobocza wzmacniają efekt głębi.
    const double laneMarkerOffset = std::fmod(displayDistance * 0.88, 66.0);
    if (graphicsReduction() < 2) {
        for (double edge : {roadLeft - 6.0, roadLeft + roadWidth}) {
            for (double y = laneMarkerOffset - 66; y < h; y += 66)
                painter.fillRect(QRectF(edge, y, 6, 33), QColor(245, 240, 218));
        }
        for (int lane = 0; lane < 3; ++lane)
            painter.fillRect(QRectF(roadLeft + (lane + .19)*laneWidth, 0,
                                    laneWidth*.62, h), QColor(255, 255, 255, 9));
    }
    painter.setBrush(QColor(224, 229, 221, 210));
    for (int divider = 1; divider <= 2; ++divider) {
        const double x = roadLeft + laneWidth * divider;
        for (double y = -66.0 + laneMarkerOffset; y < h + 66.0; y += 66.0) {
            const double depth = race::depth(y, h, 66.0);
            const double dashH = 9.0 + depth * 25.0, dashW = 1.0 + depth * 1.8;
            painter.drawRoundedRect(QRectF(x - dashW / 2.0, y, dashW, dashH), dashW / 2.0, dashW / 2.0);
        }
    }
    const double treeShift = std::fmod(displayDistance * 0.19, 118.0);
    for (int side : {-1, 1}) for (int i = -1; i < race::treeRows(height()); ++i) {
        const double y = i * 118.0 + treeShift - 25.0;
        const double depth = qBound(0.0, (y + 25.0) / (h + 50.0), 1.0);
        const double size = 8.0 + depth * 18.0;
        const double x = side < 0 ? roadLeft - 30.0 - size : roadLeft + roadWidth + 30.0;
        painter.setPen(Qt::NoPen);
        if (graphicsReduction() < 2 && visual::sprite(painter, QStringLiteral("biofeedback.tree.v1"), QSize(60, 70),
                QRectF(x - size * 0.1, y - size * 0.1, size * 1.2, size * 1.4),
                [](QPainter& layer) {
                    layer.fillRect(QRectF(26, 32.5, 8, 32.5), QColor(91, 66, 45));
                    layer.setBrush(QColor(35, 103, 53));
                    layer.drawEllipse(QRectF(5, 5, 50, 50));
                })) continue;
        painter.setBrush(QColor(91, 66, 45));
        painter.drawRect(QRectF(x + size * 0.42, y + size * 0.55, size * 0.16, size * 0.65));
        painter.setBrush(QColor(35, 103, 53));
        painter.drawEllipse(QRectF(x, y, size, size));
    }

    // Traffic stays in spawn order. Keep the merge cursor across draws in this frame.
    int previousIndex = 0;
    for (int i = 0; i < m_obstacles.size(); ++i) {
        auto obstacle = m_obstacles.at(i);
        if (alpha < 1.0 && !obstacle.rect.isEmpty()) {
            while (previousIndex < m_previousObstacles.size() &&
                   m_previousObstacles.at(previousIndex).id < obstacle.id)
                ++previousIndex;
            if (previousIndex < m_previousObstacles.size()) {
                const auto& prior = m_previousObstacles.at(previousIndex);
                if (prior.id == obstacle.id && !prior.rect.isEmpty())
                    obstacle.rect.moveTopLeft(blendPosition(prior.rect.topLeft(),
                                                            obstacle.rect.topLeft(), alpha));
            }
        }
        if (obstacle.rect.isEmpty() || obstacle.rect.bottom() < -16.0 ||
            obstacle.rect.top() > h + 4.0) continue;
        const double depth = qBound(0.0, (obstacle.rect.center().y() + 70.0) / (h + 70.0), 1.0);
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(18, 22, 28, 75));
        painter.drawEllipse(QRectF(obstacle.rect.left() - 3.0, obstacle.rect.bottom() - 3.0,
                                   obstacle.rect.width() + 6.0, 9.0 + depth * 5.0));
        if (obstacle.boostCell) {
            const double bob = std::sin(m_animationTime * 5.0 + obstacle.rect.y() * 0.03) * 3.0;
            const QRectF token(obstacle.rect.center().x() - obstacle.rect.width() * 0.30,
                               obstacle.rect.center().y() - obstacle.rect.height() * 0.30 + bob,
                               obstacle.rect.width() * 0.60, obstacle.rect.height() * 0.60);
            painter.setPen(QPen(QColor(255, 245, 180), 2.0));
            painter.setBrush(QColor(255, 183, 42, 220));
            if (graphicsReduction() == 0) {
                painter.setBrush(QColor(48,34,19,180));
                painter.drawEllipse(token);
                const double angle = m_animationTime*115.0;
                const QColor gold(255,168,28);
                if (!drawGpuObject(painter,token.center(),token.width()*0.47,gold,true,angle))
                    art::crystal(painter,token.center(),token.width()*0.47,angle,gold);
            } else {
                painter.drawEllipse(token);
            }
            painter.setPen(QPen(QColor(255, 255, 225), 2.0));
            const QPointF centre = token.center();
            const double arm = qMin(token.width(), token.height()) * .28;
            painter.drawLine(centre - QPointF(0, arm), centre + QPointF(0, arm));
            painter.drawLine(centre - QPointF(arm, 0), centre + QPointF(arm, 0));
            continue;
        }
        if (m_live.visible() && !obstacle.passed) {
            // Point towards the lane displacement, then back towards the home lane.
            const double home = laneRect(obstacle.lane,0,obstacle.rect.width(),1).center().x();
            LiveHazard ahead = m_live;
            ahead.time = m_live.time < 4 ? 4.35 : m_live.time + 0.18;
            const double shift = (obstacle.lane == 2 ? -1 : 1) * w * kRoadWidthRatio * 0.13;
            const double dx = home + shift * ahead.power() - obstacle.rect.center().x();
            if (std::abs(dx) > 0.8) {
                painter.save();
                painter.translate(obstacle.rect.center());
                painter.scale(dx > 0 ? 1 : -1,1);
                const double edge = obstacle.rect.width()*0.5;
                const QPointF arrow[] = {{edge+3,-6},{edge+9,0},{edge+3,6}};
                painter.setPen(QPen(QColor(48,27,19),6));
                painter.drawPolyline(arrow,3);
                painter.setPen(QPen(QColor(255,215,85),3));
                painter.drawPolyline(arrow,3);
                painter.restore();
            }
        }
        const double pulse = 0.5 + 0.5 * std::sin(m_animationTime * 7.0 + obstacle.rect.y() * 0.02);
        painter.setBrush(QColor(190 + static_cast<int>(pulse * 35.0), 61, 58));
        painter.drawRoundedRect(obstacle.rect, 7.0, 7.0);
        const QRectF window(obstacle.rect.left() + obstacle.rect.width() * 0.18,
                            obstacle.rect.top() + obstacle.rect.height() * 0.16,
                            obstacle.rect.width() * 0.64, obstacle.rect.height() * 0.28);
        painter.setBrush(QColor(65, 87, 104));
        painter.drawRoundedRect(window, 3.0, 3.0);
        painter.setBrush(QColor(255, 222, 132, 180 + static_cast<int>(pulse * 75.0)));
        painter.drawRoundedRect(QRectF(obstacle.rect.left() + 4.0, obstacle.rect.bottom() - 8.0,
                                       qMax(1.0, obstacle.rect.width() * 0.2), 4.0), 1.5, 1.5);
        painter.drawRoundedRect(QRectF(obstacle.rect.right() - obstacle.rect.width() * 0.2 - 4.0,
                                       obstacle.rect.bottom() - 8.0, qMax(1.0, obstacle.rect.width() * 0.2),
                                       4.0), 1.5, 1.5);
    }

    // Show the selected lane while visual steering catches up.
    if (std::abs(displayLane - m_lane) > .08) {
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(155, 228, 255, 190));
        painter.drawRoundedRect(QRectF(laneRect(m_lane, 0, player.width(), 1).left(), player.bottom() + 4,
                                       m_player.width(), 3), 1.5, 1.5);
    }
    // Mark the current path without hiding the gesture instructions in the footer.
    if (isRunning() && !isPaused() && m_inputAge <= 0.35) {
        const double eta = trafficSecondsAhead();
        if (eta >= 0.0) {
            painter.save();
            const QColor alert = eta <= 0.45 ? QColor(255,83,70) : QColor(255,202,68);
            painter.setPen(QPen(alert, 3));
            const double span = player.width() * 0.65;
            for (double side : {-1.0, 1.0}) {
                const double x = player.center().x() + side * span;
                painter.drawLine(QPointF(x,player.top()),QPointF(x,player.center().y()));
                if (eta <= 0.45)
                    painter.drawLine(QPointF(x,player.top()),QPointF(x+side*6,player.top()+8));
            }
            painter.restore();
        }
    }
    const double carLeft = roadLeft + laneWidth * displayLane + (laneWidth - player.width()) / 2.0;
    QRectF car(carLeft, player.top(), player.width(), player.height());
    car.translate(0.0, std::sin(m_animationTime * 13.0) * 1.4);
    if (m_cameraShakeTimer > 0.0) {
        const double shake = m_cameraShakeTimer * 18.0;
        painter.translate(std::sin(m_animationTime * 65.0) * shake, std::cos(m_animationTime * 53.0) * shake * 0.45);
    }
    if (graphicsReduction() == 0) {
        painter.save();
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(193,239,255,42));
        for (double side : {-1.0,1.0}) {
            const QPointF lamp(car.center().x()+side*car.width()*0.29,car.top()+car.height()*0.10);
            const double length = car.height()*(m_boostTimer > 0 ? 1.15 : 0.72);
            const QPointF cone[] = {lamp,lamp+QPointF(-length*.23,-length),
                                    lamp+QPointF(length*.23,-length)};
            painter.drawConvexPolygon(cone,3);
        }
        painter.restore();
    }
    if (m_boostTimer > 0.0) {
        const double flame = 7.0 + 5.0 * (0.5 + 0.5 * std::sin(m_animationTime * 32.0));
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(255, 151, 35, 220));
        painter.drawEllipse(QRectF(car.center().x() - car.width() * 0.22, car.bottom() - 1.0,
                                   car.width() * 0.44, flame));
        painter.setBrush(QColor(255, 225, 100, 230));
        painter.drawEllipse(QRectF(car.center().x() - car.width() * 0.10, car.bottom(),
                                   car.width() * 0.20, flame * 0.62));
    }
    painter.setPen(Qt::NoPen);
    painter.setBrush(m_collisionTimer > 0.0
                         ? QColor(155, 210, 255) : QColor(55, 157, 245));
    if (graphicsReduction() == 0)
        art::glow(painter, car.center(), car.height()*.91, QColor(0, 0, 0, 165));
    painter.drawRoundedRect(car, 9.0, 9.0);
    painter.setBrush(QColor(170, 224, 250));
    painter.drawRoundedRect(QRectF(car.left() + car.width() * 0.17, car.top() + car.height() * 0.16,
                                   car.width() * 0.66, car.height() * 0.27), 4.0, 4.0);
    if (graphicsReduction() < 2) {
        painter.save();
        painter.translate(car.topLeft());
        painter.scale(car.width(), car.height());
        painter.setBrush(QColor(18, 54, 91));
        painter.drawRoundedRect(QRectF(.21, .19, .58, .21), .08, .045);
        painter.drawRoundedRect(QRectF(.22, .67, .56, .13), .06, .04);
        painter.fillRect(QRectF(.25, .21, .49, .04), QColor(139, 232, 255));
        for (double x : {.14, .66}) {
            painter.setBrush(QColor(255, 251, 207));
            painter.drawRoundedRect(QRectF(x, .065, .20, .068), .035, .02);
            painter.setBrush(QColor(255, 63, 55));
            painter.drawRoundedRect(QRectF(x, .865, .20, .07), .035, .02);
        }
        for (double x : {.41, .53}) {
            painter.fillRect(QRectF(x, .025, .06, .12), Qt::white);
            painter.fillRect(QRectF(x, .44, .06, .20), Qt::white);
            painter.fillRect(QRectF(x, .83, .06, .14), Qt::white);
        }
        painter.restore();
    }
    painter.setBrush(QColor(22, 27, 33));
    const double wheelW = qMax(2.0, car.width() * 0.12);
    const double wheelHeight = car.height() * .22;
    const double inset = car.height() * .175;
    const double wheelOffset = std::sin(m_animationTime * 11.0) * car.height() * 0.008;
    painter.drawRoundedRect(QRectF(car.left() - 2.0, car.top() + inset + wheelOffset, wheelW, wheelHeight), 2.0, 2.0);
    painter.drawRoundedRect(QRectF(car.right() - wheelW + 2.0, car.top() + inset + wheelOffset, wheelW, wheelHeight), 2.0, 2.0);
    painter.drawRoundedRect(QRectF(car.left() - 2.0, car.bottom() - inset - wheelOffset - wheelHeight, wheelW, wheelHeight), 2.0, 2.0);
    painter.drawRoundedRect(QRectF(car.right() - wheelW + 2.0, car.bottom() - inset - wheelOffset - wheelHeight, wheelW, wheelHeight), 2.0, 2.0);
    painter.restore();

    // Keep the widget painter's pen, font and brush unchanged for callers.
    painter.save();
    painter.fillRect(QRectF(0.0, 0.0, w, 90.0), QColor(8, 21, 40, 211));
    painter.setPen(Qt::white);
    const bool small = race::compact(width());
    QFont hud(QStringLiteral("Arial"));
    hud.setPixelSize(small ? 12 : 15);
    hud.setBold(true);
    painter.setFont(hud);
    const int column = qMax(0, width() / 2 - 14);
    const QFontMetrics metrics(hud);
    const auto stat = [&](int row, bool right, const QString& value) {
        if (row != 0) {
            painter.drawText(QRect(right ? width() - column - 8 : 8, 4 + row * 20, column, 20),
                             Qt::AlignVCenter | (right ? Qt::AlignRight : Qt::AlignLeft),
                             metrics.elidedText(value, Qt::ElideRight, column));
            return;
        }
        drawHud(painter, QRect(right ? width() - column - 8 : 8, 4 + row * 20, column, 20),
                         Qt::AlignVCenter | (right ? Qt::AlignRight : Qt::AlignLeft),
                         metrics.elidedText(value, Qt::ElideRight, column), right);
    };
    stat(0, false, QStringLiteral("Wynik: %1").arg(getScore()));
    stat(0, true, QStringLiteral("Życia: %1").arg(m_lives));
    stat(1, false, QStringLiteral("%1 m").arg(static_cast<int>(displayDistance / 10.0)));
    const double logicalSpeed = m_roadSpeed;
    stat(1, true, QStringLiteral("%1 km/h").arg(qRound(logicalSpeed * 0.36)));
    stat(2, true, QStringLiteral("Etap %1").arg(chapter));
    stat(3, true, QStringLiteral("Ogniwa: %1").arg(m_collectiblesCollected));
    if (m_passStreak > 1) stat(3, false, QStringLiteral("Seria ×%1").arg(m_passStreak));
    painter.fillRect(QRectF(0.0, 87.0, w * race::progress(displayDistance), 3.0), QColor(90, 220, 160));
    const QRectF track(8.0, 50.0, race::gaugeWidth(w), 9.0);
    painter.setPen(QPen(QColor(255, 255, 255, 180), 1));
    painter.setBrush(QColor(20, 25, 30, 170));
    painter.drawRoundedRect(track, 4.0, 4.0);
    const double ready = m_boostCooldown <= 0.0 ? 1.0 : 1.0 - qBound(0.0, m_boostCooldown / kBoostCooldown, 1.0);
    painter.setPen(Qt::NoPen);
    const bool holding = m_boostGestureActive && m_boostCooldown <= 0.0;
    const bool release = holding && race::canRelease(m_boostGestureSeconds);
    const double fill = holding ? race::charge(m_boostGestureSeconds) : ready;
    painter.setBrush(holding && !release ? QColor(111, 190, 245)
                     : m_boostTimer > 0.0 ? QColor(255, 194, 55) : QColor(70, 205, 130));
    if (track.width() > 2.0)
        painter.drawRoundedRect(QRectF(track.left() + 1, track.top() + 1,
                                       (track.width() - 2) * fill, 7), 3, 3);

    hud.setPixelSize(small ? 12 : 14);
    hud.setBold(false);
    painter.setFont(hud);
    painter.setPen(Qt::white);
    const int footer = race::footerHeight(height());
    const QFontMetrics labels(hud);
    const auto line = [&](int bottom, const QString& value) {
        const int space = qMax(0, width() - 16);
        painter.drawText(QRect(8, height() - bottom, space, 24), Qt::AlignCenter,
                         labels.elidedText(value, Qt::ElideRight, space));
    };
    const bool waiting = isRunning() && !isPaused() && m_inputAge > 0.35;
    if (footer) {
        painter.fillRect(QRect(0, height() - footer, width(), footer), QColor(15, 23, 32, 195));
        if (footer == 48) {
            static const QString goals[] = {
                QStringLiteral("Dowieź zapasy do doliny"), QStringLiteral("Zaopatrz górską stację"),
                QStringLiteral("Dotrzyj do ratowników"), QStringLiteral("Dostarcz leki do schroniska"),
                QStringLiteral("Odwieź ekipę do bazy"), QStringLiteral("Utrzymaj szlak dostaw")
            };
            if (m_deliveryTimer > 0 && chapter > 1)
                line(48, m_deliveryBonus == 75 ? QStringLiteral("Bez kolizji · +75 pkt")
                                               : QStringLiteral("Dostawa · +50 pkt"));
            else line(48, QStringLiteral("%1 m · %2").arg(race::metresLeft(displayDistance))
                     .arg(goals[qMin(chapter - 1, 5)]));
        }
        if (waiting) line(24, QStringLiteral("Jazda wstrzymana"));
        else if (isPaused()) line(24, QStringLiteral("Pauza"));
        else if (m_boostNeedsRelease && m_boostCooldown <= 0.0)
            line(24, QStringLiteral("Dopalacz • wróć do 60%"));
        else if (release) line(24, QStringLiteral("Zwolnij do 60% · %1 s")
            .arg(qMax(0.0, std::ceil((1.2 - m_boostGestureSeconds) * 10) / 10), 0, 'f', 1));
        else if (holding) line(24, m_boostGestureSeconds < 0.25
            ? QStringLiteral("Przytrzymaj…") : QStringLiteral("Zwolnij i spróbuj ponownie"));
        else if (m_collisionTimer > 0.0)
            line(24, QStringLiteral("Ochrona · %1 s").arg(m_collisionTimer, 0, 'f', 1));
        else if (m_boostTimer > 0.0) line(24, QStringLiteral("Dopalacz aktywny"));
        else if (m_boostCooldown > 0.0)
            line(24, QStringLiteral("Dopalacz za %1 s").arg(static_cast<int>(std::ceil(m_boostCooldown))));
        else line(24, small ? QStringLiteral("Dopalacz: 95% → 60%")
                            : QStringLiteral("Tensometr zmienia pas · Dopalacz: przytrzymaj 95% i zwolnij"));
    }
    if (waiting) {
        painter.fillRect(QRectF(0.0, h * 0.42, w, h * 0.16), QColor(15, 23, 32, 220));
        painter.setPen(Qt::white);
        painter.drawText(QRectF(8.0, h * 0.42, qMax(0.0, w - 16.0), h * 0.16),
                         Qt::AlignCenter | Qt::TextWordWrap, QStringLiteral("Oczekiwanie na sygnał tensometru"));
    }
    if (!isRunning() && m_lives <= 0) {
        painter.fillRect(rect(), QColor(0, 0, 0, 175));
        painter.setPen(Qt::white);
        hud.setPixelSize(qBound(10, qMin(width() / 17, height() / 8), 27));
        hud.setBold(true);
        painter.setFont(hud);
        QString summary = QStringLiteral("Koniec trasy\nWynik: %1").arg(getScore());
        if (height() >= 150 && width() >= 190)
            summary += QStringLiteral("\nDostawy: %1\nBez kolizji: %2\nNajlepsza seria: %3")
                .arg(chapter - 1).arg(m_cleanDeliveries).arg(m_bestStreak);
        painter.drawText(rect(), Qt::AlignCenter, summary);
    }
    painter.restore();
}

} // namespace games
