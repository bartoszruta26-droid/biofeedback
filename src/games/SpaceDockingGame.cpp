#include "games/ControlGuide.hpp"
#include "games/ArcadeArt.hpp"
#include "games/SpaceDockingGame.hpp"

#include <QPainter>
#include <QPixmap>
#include <QPixmapCache>
#include <QPaintEngine>
#include <QPaintEvent>
#include <QPolygonF>
#include <QFont>
#include <algorithm>
#include <cmath>

namespace games {
namespace {
constexpr double kNeutral = 18.0;
constexpr double kSwitchForce = 85.0;
constexpr double kMinHold = 0.65;
constexpr double kMaxHold = 2.0;
constexpr double kReleaseWindow = 0.25;
constexpr double kSignalTimeout = 0.35;
constexpr int kMissionCount = 5;
}

SpaceDockingGame::SpaceDockingGame(QWidget* parent) : GameEngine(parent)
{
    enableGlPresentation();
    setMinimumSize(320, 240);
    connect(this, &GameEngine::gamePaused, this, &SpaceDockingGame::invalidateInput);
}

QString SpaceDockingGame::gameName() const
{
    return QStringLiteral("Space Docking — Dokowanie statku");
}

void SpaceDockingGame::initialize()
{
    m_docked = 0;
    m_lives = 3;
    m_feedback.clear();
    resetApproach();
    setScore(0);
}

void SpaceDockingGame::resetApproach()
{
    m_axis = Axis::Alignment;
    m_distance = m_previousDistance = 0.92;
    m_offset = m_previousOffset = (m_docked % 2 == 0 ? -1.0 : 1.0) *
        (0.24 + 0.02 * m_docked);
    invalidateInput();
}

void SpaceDockingGame::invalidateInput()
{
    m_inputClock.invalidate();
    m_armed = false;
    m_hold = m_interrupted = false;
    m_releaseStart = -1.0;
    m_holdSeconds = m_force = 0.0;
    m_approachSpeed = m_alignmentSpeed = 0.0;
    m_previousDistance = m_distance;
    m_previousOffset = m_offset;
}

bool SpaceDockingGame::hasFreshSignal() const
{
    return m_armed && m_inputClock.isValid() &&
        m_inputClock.nsecsElapsed() / 1.0e9 <= kSignalTimeout;
}

bool SpaceDockingGame::handleInput(double value)
{
    if (!isRunning() || isPaused() || !std::isfinite(value))
        return false;
    if (!hasFreshSignal()) invalidateInput();
    m_inputClock.start();
    m_force = qBound(0.0, value, 100.0);
    if (!m_armed) {
        m_armed = m_force <= kNeutral;
        return true;
    }
    if (m_hold) {
        const double elapsed = gestureSeconds(m_holdSeconds);
        // A real release passes through intermediate samples. Only accept
        // a single descent after a valid hold, with a bounded release time.
        if (m_releaseStart < 0 && m_force < kSwitchForce) {
            m_releaseStart = elapsed;
            m_interrupted = elapsed < kMinHold || elapsed > kMaxHold;
        }
        if (m_releaseStart >= 0 &&
            (elapsed - m_releaseStart > kReleaseWindow + 1e-9 || m_force >= kSwitchForce))
            m_interrupted = true;
        if (m_force <= kNeutral) {
            if (!m_interrupted) {
                m_axis = m_axis == Axis::Alignment ? Axis::Approach : Axis::Alignment;
                m_feedback = QStringLiteral("Zmieniono oś sterowania");
            } else {
                m_feedback = QStringLiteral("Gest anulowany — powtórz zmianę osi");
            }
            m_hold = m_interrupted = false;
            m_releaseStart = -1.0;
            m_holdSeconds = 0.0;
        }
    } else if (m_force >= kSwitchForce) {
        beginGesture();
        m_hold = true;
        m_interrupted = false;
        m_holdSeconds = 0.0;
    }
    return true;
}

double SpaceDockingGame::tolerance() const
{
    return 0.09 - 0.009 * m_docked;
}

double SpaceDockingGame::speedLimit() const
{
    return 0.12 - 0.008 * m_docked;
}

void SpaceDockingGame::update(double dt)
{
    if (!isRunning() || isPaused() || !std::isfinite(dt) || dt <= 0.0)
        return;
    if (!hasFreshSignal()) {
        invalidateInput();
        return;
    }
    dt = qMin(dt, 0.1);
    m_previousDistance = m_distance;
    m_previousOffset = m_offset;
    if (m_hold && !m_interrupted)
        m_holdSeconds = qMin(3.0, m_holdSeconds + dt);

    // Inactive axis and neutral/gesture input brake, with simulated inertia.
    double desiredApproach = 0.0, desiredAlignment = 0.0;
    if (!m_hold && m_force > kNeutral && m_force < kSwitchForce) {
        if (m_axis == Axis::Approach)
            desiredApproach = 0.30 * (m_force - kNeutral) / (kSwitchForce - kNeutral);
        else
            desiredAlignment = 0.30 * qBound(-1.0, (m_force - 50.0) / 32.0, 1.0);
    }
    const double gain = 1.0 - std::exp(-4.5 * dt);
    m_approachSpeed += (desiredApproach - m_approachSpeed) * gain;
    desiredAlignment += 0.08 * m_live.current();
    m_alignmentSpeed += (desiredAlignment - m_alignmentSpeed) * gain;
    m_distance = qMax(0.0, m_distance - m_approachSpeed * dt);
    m_offset = qBound(-0.5, m_offset + m_alignmentSpeed * dt, 0.5);

    if (m_distance > 0.035) return;

    // Contact is resolved once, using the current simulated position/velocity.
    if (std::abs(m_offset) <= tolerance() && m_approachSpeed <= speedLimit() &&
        std::abs(m_alignmentSpeed) <= speedLimit()) {
        const int bonus = qRound(50.0 * (1.0 - std::abs(m_offset) / tolerance()));
        ++m_docked;
        addScore(100 + bonus);
        m_feedback = QStringLiteral("Dokowanie udane");
        if (m_docked >= kMissionCount) {
            invalidateInput();
            finishSession(true);
            return;
        }
    } else {
        --m_lives;
        m_feedback = QStringLiteral("Nieudane podejście — wyrównaj i zwolnij");
        if (m_lives <= 0) {
            invalidateInput();
            finishSession(false);
            return;
        }
    }
    resetApproach();
}

void SpaceDockingGame::render(QPainter& painter)
{
    drawScene(painter, m_distance, m_offset);
}

void SpaceDockingGame::renderInterpolated(QPainter& painter, double alpha)
{
    alpha = qBound(0.0, alpha, 1.0);
    const auto pose = visual::interpolate(m_previousDistance, m_previousOffset,
        m_distance, m_offset, alpha, vectorWaves());
    drawScene(painter, pose.x, pose.y);
}

void SpaceDockingGame::paintEvent(QPaintEvent* event)
{
    if (glSceneVisible()) return;
    Q_UNUSED(event);
    QPainter painter(this);
    if (isRunning()) renderMeasured(painter, renderInterpolationAlpha());
    else render(painter);
}

void SpaceDockingGame::drawScene(QPainter& painter, double distance, double offset)
{
    painter.setRenderHint(QPainter::Antialiasing, graphicsReduction() < 2);
    const double w = width(), h = height();
    if (w <= 0 || h <= 0) return;
    const double u = qMin(w / 640.0, h / 480.0);
    const QPointF port(w * 0.80, h * 0.52);
    const QPointF ship(port.x() - distance * w * 0.66, port.y() + offset * h * 0.60);
    const int stars = graphicsReduction() == 2 ? 12 : graphicsReduction() == 1 ? 24 : 36;
    const auto background = [&](QPainter& target) {
        art::orbit(target, rect(), graphicsReduction());
        target.setRenderHint(QPainter::Antialiasing, graphicsReduction() < 2);
        target.setPen(Qt::NoPen);
        target.setBrush(QColor(144, 178, 215));
        for (int i = 0; i < stars; ++i)
            target.drawEllipse(QPointF(w * ((i * 73 + 19) % 211) / 211.0,
                                       h * ((i * 97 + 31) % 197) / 197.0),
                               qMax(1.0, u), qMax(1.0, u));
    };
    static const bool cache = qgetenv("BIOFEEDBACK_CACHE_STARS") == "1";
    bool drawn = false;
    if (cache && w * h <= 1920.0 * 1080 && devicePixelRatioF() == 1.0 &&
        painter.paintEngine() && painter.paintEngine()->type() == QPaintEngine::OpenGL2 &&
        QPixmapCache::cacheLimit() * 1024.0 >= w * h * 4) {
        const auto key = QStringLiteral("biofeedback.docking.v1.%1.%2.%3")
            .arg(width()).arg(height()).arg(stars);
        QPixmap layer;
        if (!QPixmapCache::find(key, &layer)) {
            layer = QPixmap(size());
            if (!layer.isNull()) {
                QPainter build(&layer);
                if (build.isActive()) {
                    background(build);
                    build.end();
                    QPixmapCache::insert(key, layer);
                } else {
                    layer = QPixmap();
                }
            }
        }
        if (!layer.isNull()) {
            painter.drawPixmap(0, 0, layer);
            drawn = true;
        }
    }
    if (!drawn) background(painter);
    if (graphicsReduction() == 0) {
        painter.save();
        painter.setPen(Qt::NoPen);
        // Distant moons move more slowly than the station during approach.
        for (int i=0; i<2; ++i) {
            const double r = (i ? 16 : 38)*u;
            const QPointF moon(w*(0.16+0.22*i+distance*(0.04+0.09*i)),h*(0.32-0.09*i));
            painter.setBrush(QColor(84,137,184,125));
            painter.drawEllipse(moon,r,r);
            painter.setBrush(QColor(14,32,67,210));
            painter.drawEllipse(moon+QPointF(r*.18,r*.16),r*.91,r*.91);
        }
        painter.restore();
    }
    drawAtmosphere(painter, Atmosphere::Stars,rect(),QPointF(ship.x()/w,ship.y()/h));
    if (graphicsReduction() < 2) {
        painter.save();
        const bool aligned = std::abs(offset) <= tolerance();
        const QColor guide = aligned ? QColor(85,240,195) : QColor(255,182,89);
        const double reach = port.x()-ship.x();
        if (reach > 42*u) {
            painter.setPen(QPen(guide,1.6*u));
            for (int i=1; i<=3; ++i) {
                const double t = i*0.25;
                const QPointF pos = ship+(port-ship)*t;
                const double size = (7-3*t)*u;
                const QPointF mark[] = {pos-QPointF(size,size),pos,pos+QPointF(-size,size)};
                painter.drawPolyline(mark,3);
            }
        }
        // Solar array wings behind the station, outside the approach corridor.
        if (!graphicsReduction()) {
            painter.setPen(QPen(QColor(112,163,197),3*u));
            painter.drawLine(port+QPointF(28*u,-119*u),port+QPointF(28*u,119*u));
            for (int side : {-1,1}) {
                const QPointF base = port+QPointF(28*u,side*96*u);
                painter.fillRect(QRectF(base.x()-37*u,base.y()-20*u,74*u,40*u),QColor(116,172,209));
                for (int row=0; row<3; ++row)
                    for (int col=0; col<6; ++col)
                        painter.fillRect(QRectF(base.x()+(12*col-35)*u,base.y()+(13*row-18)*u,
                                                10*u,11*u),QColor(25,57+6*col,123+15*row));
            }
        }
        painter.restore();
    }
    painter.setBrush(QColor(144, 178, 215));
    painter.setPen(QPen(QColor(75, 181, 190, 130), 1.0, Qt::DashLine));
    const double corridor = tolerance() * h * 0.60;
    painter.drawLine(QPointF(w * 0.10, port.y() - corridor), QPointF(port.x(), port.y() - corridor));
    painter.drawLine(QPointF(w * 0.10, port.y() + corridor), QPointF(port.x(), port.y() + corridor));
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(70, 95, 125));
    painter.drawRoundedRect(QRectF(port.x(), port.y() - 70*u, 55*u, 140*u), 6*u, 6*u);
    painter.setBrush(QColor(72, 152, 205));
    painter.drawRect(QRectF(port.x()+10*u, port.y()-60*u, 36*u, 32*u));
    painter.drawRect(QRectF(port.x()+10*u, port.y()+28*u, 36*u, 32*u));
    painter.setPen(QPen(QColor(79, 226, 179), 3*u));
    painter.setBrush(QColor(18, 42, 60));
    painter.drawEllipse(port, 7*u, qMax(7*u, corridor));
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(110, 211, 251));
    QPolygonF hull;
    hull << ship + QPointF(16*u, 0) << ship + QPointF(-11*u, -9*u)
         << ship + QPointF(-7*u, 0) << ship + QPointF(-11*u, 9*u);
    if (graphicsReduction() < 2) {
        painter.save();
        painter.setBrush(QColor(0,8,19,qRound(140*qBound(0.0,1-distance*6,1.0))));
        painter.drawPolygon(hull.translated(9*u,(6+offset*12)*u));
        painter.restore();
    }
    painter.drawPolygon(hull);
    if (m_approachSpeed > 0.03) {
        if (graphicsReduction() == 0)
            art::glow(painter, ship + QPointF(-14*u, 0), 19*u, QColor(255, 171, 75, 182));
        painter.setBrush(QColor(250, 169, 69));
        painter.drawEllipse(ship + QPointF(-14*u, 0), 5*u, 3*u);
    }

    // Keep the approach guidance outside the flight corridor.
    if (isRunning() && !isPaused() && hasFreshSignal() && !m_hold) {
        const bool aligned = std::abs(offset) <= tolerance();
        const bool fast = m_approachSpeed > speedLimit() || std::abs(m_alignmentSpeed) > speedLimit();
        painter.setPen(aligned && !fast ? QColor(115,240,193) : QColor(255,208,110));
        painter.setFont(QFont(QStringLiteral("Arial"), qMax(9, qRound(11*u)), QFont::Bold));
        const int trim = qRound(controlGuide::trimForce(m_live.current()));
        const int limit = controlGuide::approachLimit(speedLimit(), kNeutral, kSwitchForce);
        QString hint;
        if (fast)
            hint = QStringLiteral("Hamuj • zwolnij do 18%");
        else if (m_axis == Axis::Approach && !aligned)
            hint = QStringLiteral("Zatrzymaj podejście • zmień oś");
        else if (m_axis == Axis::Approach)
            hint = QStringLiteral("Podejście 19–%1% • teraz %2%").arg(limit).arg(qRound(m_force));
        else if (!aligned)
            hint = (offset < 0 ? QStringLiteral("W dół ↓ %1–84%") :
                                 QStringLiteral("W górę ↑ 19–%1%")).arg(trim + (offset < 0 ? 1 : -1));
        else
            hint = QStringLiteral("W osi • równowaga %1% • zmień oś").arg(trim);
        painter.drawText(QRectF(8, h*0.14, w-16, h*0.07), Qt::AlignCenter, hint);
    }
    painter.setFont(QFont(QStringLiteral("Arial"), qMax(10, qRound(13*u)), QFont::Bold));
    painter.setPen(Qt::white);
    drawHud(painter, QRectF(8, 4, w-16, 28*u), Qt::AlignLeft|Qt::AlignVCenter,
        QStringLiteral("SPACE DOCKING  •  %1/5  •  Życia %2  •  %3 pkt").arg(m_docked).arg(m_lives).arg(getScore()));
    painter.setFont(QFont(QStringLiteral("Arial"), qMax(9, qRound(11*u))));
    drawHud(painter, QRectF(8, 32*u, w-16, 25*u), Qt::AlignLeft|Qt::AlignVCenter,
        QStringLiteral("Oś: %1  |  Dystans: %2%  |  Prędkość: %3 / %4")
            .arg(m_axis == Axis::Alignment ? QStringLiteral("wyrównanie") : QStringLiteral("podejście"))
            .arg(qRound(distance * 100)).arg(m_approachSpeed, 0, 'f', 2).arg(speedLimit(), 0, 'f', 2), true);
    const QString status = m_docked >= kMissionCount ? QStringLiteral("MISJA UKOŃCZONA") :
        m_lives <= 0 ? QStringLiteral("KONIEC MISJI") :
        !hasFreshSignal() ? QStringLiteral("Wstrzymano — zwolnij nacisk do 18%") :
        !m_hold ? m_feedback :
        m_interrupted || (m_releaseStart < 0 && m_holdSeconds > kMaxHold)
            ? QStringLiteral("Zwolnij i spróbuj ponownie") :
        m_releaseStart >= 0 || m_holdSeconds >= kMinHold
            ? QStringLiteral("Zwolnij do 18% — zmiana osi")
            : QStringLiteral("Przytrzymaj jeszcze %1 ms").arg(int(std::ceil((kMinHold-m_holdSeconds)*1000)));
    painter.setPen(QColor(116, 229, 204));
    painter.drawText(QRectF(8, h-66*u, w-16, 25*u), Qt::AlignCenter, status);
    painter.setPen(Qt::white);
    painter.drawText(QRectF(8, h-42*u, w-16, 40*u), Qt::AlignCenter|Qt::TextWordWrap,
        QStringLiteral("Zwolnij: hamowanie. Przytrzymaj ≥85% przez 0,65–2 s i zwolnij: zmiana osi."));
}

} // namespace games
