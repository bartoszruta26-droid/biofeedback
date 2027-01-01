#include "games/ArcadeArt.hpp"
#include "games/ScorchedEarthGame.hpp"
#include <QResizeEvent>
#include <QPainter>
#include <QFont>
#include <algorithm>
#include <cmath>

namespace games {

ScorchedEarthGame::ScorchedEarthGame(QWidget *parent)
    : GameEngine(parent)
    , m_aimDegrees(45.0)
    , m_power(0.82)
    , m_wind(0.0)
    , m_enemyDelay(0.0)
    , m_playerShotDelay(2.0)
    , m_gravity(220.0)
    , m_playerHealth(100)
    , m_enemyHealth(100)
    , m_round(1)
    , m_playerTurn(true)
{
    enableGlPresentation();
    setFocusPolicy(Qt::NoFocus);
    connect(this, &GameEngine::gamePaused, this, [this]() { m_sensorClock.invalidate(); m_hasSensorSample = false; m_playerShotDelay = m_playerShotInterval; });
}

QString ScorchedEarthGame::gameName() const
{
    return QStringLiteral("Scorched Earth Force Trainer");
}

void ScorchedEarthGame::initialize()
{
    m_projectiles.clear();
    m_previousProjectilePositions.clear();
    m_lastResult.clear();
    m_lastAngle = 0.0;
    m_aimDegrees = 45.0;
    m_power = 0.82;
    m_wind = 0.0;
    m_enemyDelay = 0.0;
    m_playerShotDelay = m_playerShotInterval;
    m_sensorClock.invalidate();
    m_hasSensorSample = false;
    const double scaleY = qMax(0.25, height() / 480.0);
    m_gravity = 220.0 * scaleY;
    m_playerHealth = 100;
    m_enemyHealth = 100;
    m_round = 1;
    m_playerTurn = true;
    buildTerrain();
    updateTankPositions();
}

void ScorchedEarthGame::resizeEvent(QResizeEvent* event)
{
    const QSize oldSize = event->oldSize();
    const QSize newSize = event->size();
    if (oldSize.width() > 0 && oldSize.height() > 0 &&
        newSize.width() > 0 && newSize.height() > 0) {
        const double scaleX = static_cast<double>(newSize.width()) / oldSize.width();
        const double scaleY = static_cast<double>(newSize.height()) / oldSize.height();
        for (QPointF& point : m_terrain)
            point = QPointF(point.x() * scaleX, point.y() * scaleY);
        auto scaleRect = [scaleX, scaleY](QRectF& rect) {
            rect = QRectF(rect.x() * scaleX, rect.y() * scaleY,
                          rect.width() * scaleX, rect.height() * scaleY);
        };
        scaleRect(m_playerTank);
        scaleRect(m_enemyTank);
        for (Projectile& projectile : m_projectiles) {
            projectile.position = QPointF(projectile.position.x() * scaleX,
                                           projectile.position.y() * scaleY);
            projectile.velocity = QPointF(projectile.velocity.x() * scaleX,
                                           projectile.velocity.y() * scaleY);
        }
    }
    GameEngine::resizeEvent(event);
    if (width() > 0 && height() > 0)
        m_gravity = 220.0 * qMax(0.25, height() / 480.0);
    if (m_terrain.isEmpty() && width() > 0 && height() > 0) {
        buildTerrain();
        updateTankPositions();
    }
    m_previousProjectilePositions.clear();
    for (const Projectile& projectile : m_projectiles)
        m_previousProjectilePositions.push_back(projectile.position);
}

void ScorchedEarthGame::buildTerrain()
{
    m_terrain.clear();
    const double scaleX = qMax(0.25, width() / 640.0);
    const int step = qMax(2, qRound(16.0 * scaleX));
    for (int x = 0; x <= width(); x += step) {
        const double logicalX = x / scaleX;
        const double y = height() * 0.70
            + std::sin(logicalX * 0.009) * height() * 0.075
            + std::sin(logicalX * 0.021 + 0.8) * height() * 0.025;
        m_terrain << QPointF(x, qBound(height() * 0.52, y, height() * 0.84));
    }
    if (m_terrain.isEmpty() || m_terrain.last().x() < width())
        m_terrain << QPointF(width(), height() * 0.70);
}

double ScorchedEarthGame::terrainY(double x) const
{
    if (m_terrain.isEmpty())
        return height() * 0.7;
    x = qBound(0.0, x, static_cast<double>(width()));
    for (int i = 1; i < m_terrain.size(); ++i) {
        const QPointF& a = m_terrain[i - 1];
        const QPointF& b = m_terrain[i];
        if (x <= b.x()) {
            const double span = qMax(1.0, b.x() - a.x());
            const double t = (x - a.x()) / span;
            return a.y() + (b.y() - a.y()) * t;
        }
    }
    return m_terrain.last().y();
}

void ScorchedEarthGame::updateTankPositions()
{
    const double scaleX = qMax(0.25, width() / 640.0);
    const double scaleY = qMax(0.25, height() / 480.0);
    const double tankWidth = 36.0 * scaleX;
    const double tankHeight = 20.0 * scaleY;
    const double playerX = qMin(72.0 * scaleX, width() * 0.18);
    const double enemyX = qMax(playerX + 80.0 * scaleX, width() - 108.0 * scaleX);
    m_playerTank = QRectF(playerX, terrainY(playerX + tankWidth * 0.5) - tankHeight,
                          tankWidth, tankHeight);
    m_enemyTank = QRectF(enemyX, terrainY(enemyX + tankWidth * 0.5) - tankHeight,
                         tankWidth, tankHeight);
}

bool ScorchedEarthGame::handleInput(double value)
{
    if (!isRunning() || isPaused() || !std::isfinite(value))
        return false;
    const double normalized = qBound(0.0, value / 100.0, 1.0);
    if (!m_sensorClock.isValid() || m_sensorClock.elapsed() > 350) m_playerShotDelay = m_playerShotInterval;
    m_sensorClock.restart();
    m_hasSensorSample = true;
    m_aimDegrees = 15.0 + normalized * 65.0;
    return true;
}

bool ScorchedEarthGame::freshInput() const
{
    return m_hasSensorSample && m_sensorClock.isValid() && m_sensorClock.elapsed() <= 350;
}

QString ScorchedEarthGame::turnLabel() const
{
    if (isPaused()) return QStringLiteral("Pauza");
    if (!isRunning()) return QStringLiteral("Koniec tury");
    if (!freshInput()) return QStringLiteral("Czekam na sygnał");
    if (!m_projectiles.isEmpty())
        return m_projectiles.first().playerOwned ? QStringLiteral("Twój pocisk w locie")
                                                 : QStringLiteral("Pocisk rywala w locie");
    if (!m_playerTurn) return QStringLiteral("Ruch przeciwnika");
    return QStringLiteral("Strzał za %1 s").arg(std::ceil(m_playerShotDelay*10)/10,0,'f',1);
}

ScorchedEarthGame::Projectile ScorchedEarthGame::launchState(bool playerOwned) const
{
    const QRectF& tank = playerOwned ? m_playerTank : m_enemyTank;
    const double angle = (playerOwned ? m_aimDegrees : 42.0) * 3.14159265358979323846 / 180.0;
    const double scaleX = qMax(0.25, width() / 640.0);
    const double scaleY = qMax(0.25, height() / 480.0);
    const double speed = 420.0 * (playerOwned ? m_power : 0.78);
    const double direction = playerOwned ? 1.0 : -1.0;
    Projectile projectile;
    projectile.position = QPointF(playerOwned ? tank.right() : tank.left(),
                                  tank.top() + 2.0);
    projectile.velocity = QPointF(direction * std::cos(angle) * speed * scaleX,
                                  -std::sin(angle) * speed * scaleY);
    projectile.playerOwned = playerOwned;
    projectile.active = true;
    return projectile;
}

void ScorchedEarthGame::fireProjectile(bool playerOwned)
{
    if (!isRunning() || !m_projectiles.isEmpty())
        return;
    m_projectiles.push_back(launchState(playerOwned));
    if (playerOwned) {
        m_lastAngle = m_aimDegrees;
        m_lastResult.clear();
        m_playerTurn = false;
    }
}

void ScorchedEarthGame::applyCrater(double x)
{
    const double scaleX = qMax(0.25, width() / 640.0);
    const double scaleY = qMax(0.25, height() / 480.0);
    const double radius = 38.0 * scaleX;
    for (QPointF& point : m_terrain) {
        const double distance = std::abs(point.x() - x);
        if (distance >= radius)
            continue;
        const double depth = 22.0 * scaleY * (1.0 - distance / radius);
        point.setY(qMin(static_cast<double>(height() - 12), point.y() + depth));
    }
    updateTankPositions();
}

void ScorchedEarthGame::resolveImpact(const QPointF& point, bool playerOwned)
{
    if (playerOwned && m_enemyTank.adjusted(-5, -5, 5, 5).contains(point)) {
        m_lastResult = QStringLiteral("Trafienie +25");
        m_enemyHealth -= 25;
        addScore(25);
        if (m_enemyHealth <= 0) {
            addScore(100);
            ++m_round;
            m_enemyHealth = 100;
            m_playerHealth = qMin(100, m_playerHealth + 20);
            m_wind = std::sin(m_round * 0.7) * 34.0;
        }
    } else if (!playerOwned && m_playerTank.adjusted(-5, -5, 5, 5).contains(point)) {
        m_playerHealth -= 25;
        if (m_playerHealth <= 0) {
            m_playerHealth = 0;
            return; // update() publishes the terminal state after projectile cleanup.
        }
    }
    if (playerOwned && !m_enemyTank.adjusted(-5,-5,5,5).contains(point))
        m_lastResult = point.x() < m_enemyTank.left() ? QStringLiteral("Za krótko") :
                       point.x() > m_enemyTank.right() ? QStringLiteral("Za daleko") :
                       QStringLiteral("Trafienie w teren");
    applyCrater(point.x());
    if (playerOwned) {
        m_enemyDelay = 0.75;
    } else {
        m_playerTurn = true;
        m_playerShotDelay = m_playerShotInterval;
    }
}

void ScorchedEarthGame::update(double deltaTime)
{
    if (!isRunning() || isPaused() || !std::isfinite(deltaTime) || deltaTime <= 0.0)
        return;
    deltaTime = qMin(deltaTime, 0.1);

    m_previousProjectilePositions.clear();
    m_previousProjectilePositions.reserve(m_projectiles.size());
    for (const Projectile& projectile : m_projectiles)
        m_previousProjectilePositions.push_back(projectile.position);

    if (!freshInput()) { m_playerShotDelay = m_playerShotInterval; return; }
    if (m_projectiles.isEmpty() && m_playerTurn) {
        m_playerShotDelay -= deltaTime;
        if (m_playerShotDelay <= 0.0) {
            fireProjectile(true);
            m_playerShotDelay = m_playerShotInterval;
        }
    } else if (m_projectiles.isEmpty()) {
        m_enemyDelay -= deltaTime;
        if (m_enemyDelay <= 0.0)
            fireProjectile(false);
    }

    const double scaleX = qMax(0.25, width() / 640.0);
    const double scaleY = qMax(0.25, height() / 480.0);
    const double maxSegmentLength = 4.0 * qMin(scaleX, scaleY);
    for (Projectile& projectile : m_projectiles) {
        if (!projectile.active)
            continue;

        // Integrate a bounded number of micro-steps and test the whole swept
        // segment so fast shells cannot tunnel through tanks or terrain.
        const QPointF oldPosition = projectile.position;
        const QPointF oldVelocity = projectile.velocity;
        const QPointF acceleration((m_wind + 42.0 * m_live.current()) * 0.08 * scaleX, m_gravity);
        projectile.velocity = oldVelocity + acceleration * deltaTime;
        const QPointF displacement = oldVelocity * deltaTime + acceleration * (0.5 * deltaTime * deltaTime);
        // Endpoint displacement can vanish at the apex of a curved sweep.
        // Constant acceleration bounds speed by its maximum at either end.
        const double maxSpeed = qMax(std::hypot(oldVelocity.x(), oldVelocity.y()),
                                     std::hypot(projectile.velocity.x(), projectile.velocity.y()));
        const double requiredSamples = std::ceil(maxSpeed * deltaTime / maxSegmentLength);
        const int samples = static_cast<int>(qBound(1.0, requiredSamples, 256.0));
        bool impacted = false;

        for (int sample = 1; sample <= samples; ++sample) {
            const double fraction = static_cast<double>(sample) / samples;
            const double elapsed = deltaTime * fraction;
            const QPointF current = oldPosition + oldVelocity * elapsed +
                acceleration * (0.5 * elapsed * elapsed);
            const bool outside = current.x() < 0.0 || current.x() > width() ||
                current.y() > height() || current.y() < -height();
            const bool hitTerrain = !outside &&
                current.y() >= terrainY(current.x());
            const bool hitTank = !outside &&
                ((projectile.playerOwned &&
                  m_enemyTank.adjusted(-5, -5, 5, 5).contains(current)) ||
                 (!projectile.playerOwned &&
                  m_playerTank.adjusted(-5, -5, 5, 5).contains(current)));

            if (outside) {
                if (projectile.playerOwned) m_lastResult = QStringLiteral("Poza planszą");
                projectile.active = false;
                if (projectile.playerOwned)
                    m_enemyDelay = 0.75;
                else {
                    m_playerTurn = true;
                    m_playerShotDelay = m_playerShotInterval;
                }
                impacted = true;
                break;
            }
            if (hitTerrain || hitTank) {
                projectile.position = current;
                projectile.active = false;
                resolveImpact(current, projectile.playerOwned);
                if (m_playerHealth <= 0) {
                    // Finalize the scene before gameEnded observers read it.
                    m_projectiles.clear();
                    m_previousProjectilePositions.clear();
                    finishSession(false);
                    return;
                }
                impacted = true;
                break;
            }
        }

        if (!impacted)
            projectile.position = oldPosition + displacement;
    }

    m_projectiles.erase(std::remove_if(m_projectiles.begin(), m_projectiles.end(),
        [](const Projectile& projectile) { return !projectile.active; }), m_projectiles.end());
}



void ScorchedEarthGame::render(QPainter& painter)
{
    renderInterpolated(painter, 1.0);
}

void ScorchedEarthGame::renderInterpolated(QPainter& painter, double alpha)
{
    alpha = qBound(0.0, alpha, 1.0);
    art::sky(painter, rect(), QColor(55, 88, 125), QColor(219, 152, 108), graphicsReduction());
    painter.fillRect(QRect(0, height() / 2, width(), height() / 2),
                     QColor(202, 133, 83));
    painter.setRenderHint(QPainter::Antialiasing, graphicsReduction() < 2);

    drawAtmosphere(painter, Atmosphere::Hills,rect(),QPointF(.5+m_wind/100.0,.5));
    QPolygonF ground = m_terrain;
    ground << QPointF(width(), height()) << QPointF(0.0, height());
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(110, 82, 55));
    painter.drawPolygon(ground);

    painter.setBrush(QColor(65, 185, 95));
    painter.drawRoundedRect(m_playerTank, 5.0, 5.0);
    painter.setBrush(QColor(205, 90, 70));
    painter.drawRoundedRect(m_enemyTank, 5.0, 5.0);

    painter.setPen(QPen(QColor(245, 235, 190), 4));
    const double scaleX = qMax(0.25, width() / 640.0);
    const double scaleY = qMax(0.25, height() / 480.0);
    painter.drawLine(m_playerTank.center(),
        m_playerTank.center() + QPointF(std::cos(m_aimDegrees * 3.14159265358979323846 / 180.0) * 28.0 * scaleX,
                                        -std::sin(m_aimDegrees * 3.14159265358979323846 / 180.0) * 28.0 * scaleY));

    painter.setPen(Qt::NoPen);
    painter.setBrush(Qt::white);
    if (isRunning() && !isPaused() && freshInput() && m_playerTurn && m_projectiles.isEmpty()) {
        const auto shot = launchState(true);
        const QPointF acceleration((m_wind + 42.0*m_live.current()) * 0.08 * scaleX, m_gravity);
        painter.setBrush(QColor(255,230,130));
        for (int i=1; i<=12; ++i) {
            const double time = 0.075 * i;
            const QPointF p = shot.position + shot.velocity*time + acceleration*(0.5*time*time);
            if (p.x() >= width() || p.y() >= terrainY(p.x())) break;
            painter.drawEllipse(p, 2.5, 2.5);
        }
        painter.setBrush(Qt::white);
    }
    const bool blendShots = alpha < 1.0 && m_previousProjectilePositions.size() == m_projectiles.size();
    for (int i = 0; i < m_projectiles.size(); ++i) {
        const auto& pos = m_projectiles.at(i).position;
        const QPointF shot = blendShots ? blendPosition(m_previousProjectilePositions.at(i),pos,alpha) : pos;
        if (graphicsReduction()<2) {
            const double groundY = terrainY(shot.x());
            const double lift = qBound(0.0,(groundY-shot.y())/qMax(1,height()),1.0);
            painter.setBrush(QColor(30,18,14,qRound(148-106*lift)));
            painter.drawEllipse(QPointF(shot.x(),groundY+2),5.0+lift*6,2.0+lift);
            painter.setBrush(Qt::white);
        }
        if (!drawGpuObject(painter,shot,4,QColor(255,230,156),false))
            painter.drawEllipse(shot,4.0,4.0);
    }

    painter.setPen(Qt::white);
    painter.setFont(QFont(QStringLiteral("Arial"), qMax(9, qRound(13.0 * scaleY)), QFont::Bold));
    drawHud(painter, 14, 24, QStringLiteral("Wynik: %1").arg(getScore()));
    drawHud(painter, 14, 46, QStringLiteral("Twoje HP: %1").arg(m_playerHealth), true);
    painter.drawText(width() - 150, 24, QStringLiteral("Wróg HP: %1").arg(m_enemyHealth));
    painter.drawText(width() - 150, 46, QStringLiteral("Runda: %1").arg(m_round));
    painter.setFont(QFont(QStringLiteral("Arial"), 10));
    const int row = qBound(16, height()/20, 26);
    if (!m_lastResult.isEmpty() && height() >= 220)
        drawHud(painter, QRectF(4,height()-3*row,width()-8,row), Qt::AlignCenter,
                QStringLiteral("%1° • %2").arg(qRound(m_lastAngle)).arg(m_lastResult));
    drawHud(painter, QRectF(4,height()-2*row,width()-8,row), Qt::AlignCenter,
            QStringLiteral("Kąt %1° • Moc %2% • Wiatr %3").arg(qRound(m_aimDegrees))
                .arg(qRound(m_power*100)).arg(qRound(m_wind+42.0*m_live.current())));
    drawHud(painter, QRectF(4,height()-row,width()-8,row), Qt::AlignCenter, turnLabel());
}

} // namespace games
