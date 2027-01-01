#include "games/AimGeometry.hpp"
#include "games/ArcadeArt.hpp"
#include "games/ArcherGame.hpp"
#include <QResizeEvent>
#include <QPainter>
#include <QFont>
#include <algorithm>
#include <cmath>

namespace games {

ArcherGame::ArcherGame(QWidget *parent)
    : GameEngine(parent)
    , m_force(0.5)
    , m_aimAngle(-0.2)
    , m_targetDirection(1.0)
    , m_targetSpeed(55.0)
    , m_gravity(260.0)
    , m_fireCooldown(2.4)
{
    enableGlPresentation();
    setFocusPolicy(Qt::NoFocus);
    connect(this, &GameEngine::gamePaused, this, [this]() { m_sensorClock.invalidate(); m_hasSensorSample = false; m_fireCooldown = m_autoFireInterval; });
}

QString ArcherGame::gameName() const
{
    return QStringLiteral("Archer Force Trainer");
}

int ArcherGame::activeArrowCount() const
{
    return static_cast<int>(std::count_if(m_arrows.cbegin(), m_arrows.cend(),
        [](const Arrow& arrow) { return arrow.active; }));
}

void ArcherGame::initialize()
{
    m_arrows.clear();
    m_force = 0.5;
    m_aimAngle = -0.2;
    m_targetDirection = 1.0;
    const double scaleY = qMax(0.25, height() / 480.0);
    m_targetSpeed = 55.0 * scaleY;
    m_gravity = 260.0 * scaleY;
    m_fireCooldown = m_autoFireInterval;
    m_sensorClock.invalidate();
    m_hasSensorSample = false;
    m_shotsFired = 0;
    m_successfulHits = 0;
    m_missedShots = 0;
    m_shotFeedback.clear();
    repositionTarget();
    m_previousTarget = m_target;
    m_previousArrowPositions.clear();
}

void ArcherGame::resizeEvent(QResizeEvent* event)
{
    const QSize oldSize = event->oldSize();
    const QSize newSize = event->size();
    if (oldSize.width() > 0 && oldSize.height() > 0 &&
        newSize.width() > 0 && newSize.height() > 0) {
        const double scaleX = static_cast<double>(newSize.width()) / oldSize.width();
        const double scaleY = static_cast<double>(newSize.height()) / oldSize.height();
        for (Arrow& arrow : m_arrows) {
            arrow.position = QPointF(arrow.position.x() * scaleX,
                                     arrow.position.y() * scaleY);
            arrow.velocity = QPointF(arrow.velocity.x() * scaleX,
                                     arrow.velocity.y() * scaleY);
        }
    }
    GameEngine::resizeEvent(event);
    if (width() > 0 && height() > 0) {
        const double scaleY = qMax(0.25, height() / 480.0);
        m_targetSpeed = 55.0 * scaleY;
        m_gravity = 260.0 * scaleY;
        repositionTarget();
        m_previousTarget = m_target;
        for (Arrow& arrow : m_arrows) {
            if (arrow.position.x() > width() || arrow.position.y() > height())
                arrow.active = false;
        }
        m_arrows.erase(std::remove_if(m_arrows.begin(), m_arrows.end(),
            [](const Arrow& arrow) { return !arrow.active; }), m_arrows.end());
        m_previousArrowPositions.clear();
        m_previousArrowPositions.reserve(m_arrows.size());
        for (const Arrow& arrow : m_arrows)
            m_previousArrowPositions.push_back(arrow.position);
    }
}

void ArcherGame::repositionTarget()
{
    const double targetWidth = qMin(qMax(24.0, width() * 0.055),
                                    qMax(24.0, width() * 0.18));
    const double targetHeight = qMin(qMax(54.0, height() * 0.18),
                                     qMax(24.0, height() * 0.30));
    const double left = qBound(24.0, width() * 0.76,
                               qMax(24.0, width() - targetWidth - 12.0));
    const double top = qBound(height() * 0.18, height() * 0.42,
                              qMax(height() * 0.18,
                                   height() * 0.78 - targetHeight));
    m_target = QRectF(left, top, targetWidth, targetHeight);
}

bool ArcherGame::handleInput(double value)
{
    if (!isRunning() || isPaused() || !std::isfinite(value))
        return false;
    m_force = qBound(0.0, value / 100.0, 1.0);
    if (!m_sensorClock.isValid() || m_sensorClock.elapsed() > 350) m_fireCooldown = m_autoFireInterval;
    m_sensorClock.restart();
    m_hasSensorSample = true;
    m_aimAngle = 0.55 - m_force * 1.25;
    return true;
}

void ArcherGame::fireArrow()
{
    if (!isRunning() || m_fireCooldown > 0.0)
        return;
    const double scaleX = qMax(0.25, width() / 640.0);
    const double scaleY = qMax(0.25, height() / 480.0);
    const QPointF origin(width() * 0.11, height() * 0.85);
    const double speed = 780.0;
    Arrow arrow;
    arrow.position = origin;
    arrow.velocity = QPointF(std::cos(m_aimAngle) * speed * scaleX,
                             std::sin(m_aimAngle) * speed * scaleY);
    arrow.active = true;
    if (m_arrows.size() >= 8) {
        const auto oldest = std::find_if(m_arrows.begin(), m_arrows.end(),
            [](const Arrow& candidate) { return candidate.active; });
        if (oldest != m_arrows.end()) { oldest->active = false; ++m_missedShots; }
        m_arrows.erase(std::remove_if(m_arrows.begin(), m_arrows.end(),
            [](const Arrow& candidate) { return !candidate.active; }), m_arrows.end());
    }
    m_arrows.push_back(arrow);
    // Membership changed, so positional indices no longer identify the same
    // arrows (even if another arrow exits during this simulation step).
    m_previousArrowPositions.clear();
    ++m_shotsFired;
    m_fireCooldown = m_autoFireInterval;
}

void ArcherGame::update(double deltaTime)
{
    if (!isRunning() || isPaused() || !std::isfinite(deltaTime) || deltaTime <= 0.0)
        return;
    deltaTime = qMin(deltaTime, 0.1);
    m_previousTarget = m_target;
    m_previousArrowPositions.clear();
    m_previousArrowPositions.reserve(m_arrows.size());
    for (const Arrow& arrow : m_arrows)
        m_previousArrowPositions.push_back(arrow.position);

    const bool sensorFresh = m_hasSensorSample && m_sensorClock.isValid() &&
                              m_sensorClock.elapsed() <= 350;
    if (!sensorFresh) { m_fireCooldown = m_autoFireInterval; return; }
    m_fireCooldown -= deltaTime;
    if (m_fireCooldown <= 0.0) {
        fireArrow();
        m_fireCooldown = m_autoFireInterval;
    }
    m_target.translate(0.0, m_targetDirection * m_targetSpeed * deltaTime * (1.0 + 0.65 * surge()));
    if (m_target.top() < height() * 0.18) {
        m_target.moveTop(height() * 0.18);
        m_targetDirection = 1.0;
    } else if (m_target.bottom() > height() * 0.78) {
        m_target.moveBottom(height() * 0.78);
        m_targetDirection = -1.0;
    }

    // Sweep the target along the same step as the arrow. A relocated target
    // starts a new collision epoch on the next step, not retroactively.
    const QRectF targetStart = m_previousTarget;
    const QRectF targetEnd = m_target;
    const QPointF targetTravel = targetEnd.center() - targetStart.center();
    bool targetRelocated = false;
    for (Arrow& arrow : m_arrows) {
        if (!arrow.active)
            continue;
        const QPointF previous = arrow.position;
        const QPointF initialVelocity = arrow.velocity;
        const auto positionAt = [&](double t) {
            return QPointF(previous.x() + initialVelocity.x() * t,
                           aim::flightY(previous.y(), initialVelocity.y(), m_gravity, t));
        };
        arrow.position = positionAt(deltaTime);
        arrow.velocity.ry() += m_gravity * deltaTime;

        // Score at the vertical plane through the bullseye. The target moves
        // vertically during flight, so evaluate both positions at crossing.
        const double plane = targetStart.center().x();
        if (!targetRelocated && initialVelocity.x() > 0.0 &&
            previous.x() <= plane && arrow.position.x() >= plane) {
            const double t = qBound(0.0, (plane - previous.x()) / initialVelocity.x(), deltaTime);
            const QPointF contact = positionAt(t);
            const double centerY = targetStart.center().y() + targetTravel.y() * (t / deltaTime);
            const double radial = std::abs(contact.y() - centerY) / qMax(1.0, targetEnd.height() * 0.5);
            if (radial > 1.0) {
                arrow.active = false;
                ++m_missedShots;
                m_shotFeedback = contact.y() < centerY ? QStringLiteral("Za wysoko") : QStringLiteral("Za nisko");
                continue;
            }
            arrow.active = false;
            arrow.position = contact;
            const int points = radial <= 0.22 ? 30 : (radial <= 0.55 ? 20 : 10);
            m_shotFeedback = QStringLiteral("Trafienie +%1").arg(points);
            addScore(points);
            ++m_successfulHits;
            const double targetScaleY = qMax(0.25, height() / 480.0);
            m_targetSpeed = qMin(150.0 * targetScaleY, m_targetSpeed + 4.0 * targetScaleY);
            repositionTarget();
            m_previousTarget = m_target;
            targetRelocated = true;
            continue;
        }
        if (arrow.position.x() > width() || arrow.position.y() > height() ||
            arrow.position.y() < -20.0) {
            arrow.active = false;
            ++m_missedShots;
            m_shotFeedback = arrow.position.y() > height() ? QStringLiteral("Za nisko") :
                arrow.position.y() < 0 ? QStringLiteral("Za wysoko") : QStringLiteral("Pudło");
        }
    }

    const auto previousCount = m_arrows.size();
    m_arrows.erase(std::remove_if(m_arrows.begin(), m_arrows.end(),
        [](const Arrow& arrow) { return !arrow.active; }), m_arrows.end());
    if (m_arrows.size() != previousCount)
        m_previousArrowPositions.clear();
}



void ArcherGame::render(QPainter& painter)
{
    renderInterpolated(painter, 1.0);
}

void ArcherGame::renderInterpolated(QPainter& painter, double alpha)
{
    alpha = qBound(0.0, alpha, 1.0);
    art::sky(painter, rect(), QColor(28, 42, 34), QColor(55, 87, 67), graphicsReduction());
    drawAtmosphere(painter, Atmosphere::Hills,rect(),QPointF(.5,m_target.center().y()/qMax(1,height())));
    painter.setRenderHint(QPainter::Antialiasing, graphicsReduction() < 2);
    const double scaleX = qMax(0.25, width() / 640.0);
    const double scaleY = qMax(0.25, height() / 480.0);
    const QPointF origin(width() * 0.11, height() * 0.85);
    painter.setPen(QPen(QColor(130, 95, 55), 7.0 * qMin(scaleX, scaleY)));
    painter.drawLine(origin,
                     QPointF(origin.x() + std::cos(m_aimAngle) * 54.0 * scaleX,
                             origin.y() + std::sin(m_aimAngle) * 54.0 * scaleY));

    painter.setPen(QPen(QColor(235, 225, 190), 2));
    painter.setBrush(QColor(210, 70, 65));
    const QRectF displayTarget = alpha == 1.0 ? m_target :
        QRectF(blendPosition(m_previousTarget.topLeft(), m_target.topLeft(), alpha), m_target.size());
    if (graphicsReduction() < 2) {
        painter.save();
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(4,17,26,95));
        painter.drawEllipse(displayTarget.translated(5*scaleX,3*scaleY+displayTarget.y()*0.02));
        painter.restore();
    }
    painter.drawEllipse(displayTarget);
    painter.setBrush(QColor(235, 205, 90));
    painter.drawEllipse(displayTarget.center(), displayTarget.width() * 0.275, displayTarget.height() * 0.275);
    painter.setBrush(QColor(235, 245, 245));
    painter.drawEllipse(displayTarget.center(), displayTarget.width() * 0.11, displayTarget.height() * 0.11);
    painter.setBrush(QColor(55, 70, 90));
    painter.drawEllipse(displayTarget.center(), 3.0, 3.0);

    painter.setPen(QPen(QColor(235, 220, 180), 3));
    const bool blendArrows = alpha < 1.0 && m_previousArrowPositions.size() == m_arrows.size();
    for (int i = 0; i < m_arrows.size(); ++i) {
        const auto& arrow = m_arrows.at(i);
        const auto pos = blendArrows ? blendPosition(m_previousArrowPositions.at(i), arrow.position, alpha)
                                     : arrow.position;
        painter.drawLine(pos - arrow.velocity / 24.0, pos);
    }

    painter.setPen(Qt::white);
    painter.setFont(QFont(QStringLiteral("Arial"), 14, QFont::Bold));
    drawHud(painter, 14, 24, QStringLiteral("Wynik: %1").arg(getScore()));
    painter.drawText(14, 46, QStringLiteral("Celowanie: %1°")
        .arg(qRound(m_aimAngle * 180.0 / 3.14159265358979323846)));
    drawHud(painter, 14, 68, QStringLiteral("Strzały: %1 | Trafienia: %2 | Pudła: %3")
        .arg(m_shotsFired).arg(m_successfulHits).arg(m_missedShots), true);
    painter.drawText(width() - 150, 24, QStringLiteral("W locie: %1").arg(activeArrowCount()));
    const QPointF initialVelocity(std::cos(m_aimAngle) * 780.0 * scaleX,
                                  std::sin(m_aimAngle) * 780.0 * scaleY);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(245, 235, 190, 145));
    // The target moves vertically. Mark the crossing height, not a guaranteed hit.
    const double planeX = displayTarget.center().x();
    if (initialVelocity.x() > 0.0 && planeX > origin.x()) {
        const double flight = (planeX - origin.x()) / initialVelocity.x();
        for (int i = 1; i <= 18; ++i) {
            const double t = flight * i / 18.0;
            const double y = aim::flightY(origin.y(), initialVelocity.y(), m_gravity, t);
            if (y > height() || y < -20.0) break;
            if (i < 18) {
                painter.drawEllipse(QPointF(origin.x() + initialVelocity.x() * t, y), 2.0, 2.0);
            } else {
                painter.save();
                painter.setBrush(Qt::NoBrush);
                painter.setPen(QPen(QColor(15,28,44), 4));
                painter.drawEllipse(QPointF(planeX,y), 6.0, 6.0);
                painter.setPen(QPen(QColor(255,230,110), 2));
                painter.drawEllipse(QPointF(planeX,y), 6.0, 6.0);
                painter.restore();
            }
        }
    }
    painter.setPen(Qt::white);
    painter.setFont(QFont(QStringLiteral("Arial"), 10));
    const bool ready = isRunning() && !isPaused() && m_hasSensorSample &&
                       m_sensorClock.isValid() && m_sensorClock.elapsed() <= 350;
    const QString timer = ready
        ? QStringLiteral("Strzał za %1 s").arg(std::ceil(m_fireCooldown*10)/10,0,'f',1)
        : isPaused() ? QStringLiteral("Pauza") : QStringLiteral("Czekam na sygnał");
    drawHud(painter, QRectF(8,height()-28,width()-16,24), Qt::AlignCenter,
            ready && !m_shotFeedback.isEmpty() ? timer + QStringLiteral(" • ") + m_shotFeedback : timer);
}

} // namespace games
