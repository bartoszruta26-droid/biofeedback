#include "games/ControlGuide.hpp"
#include "games/ArcadeArt.hpp"
#include "games/SubmarinePilotGame.hpp"

#include <QPainter>
#include <QPaintEvent>
#include <QPolygonF>
#include <QFont>
#include <array>
#include <cmath>

namespace games {
namespace {
constexpr int kGatesPerSector = 3;
constexpr int kTotalGates = 15;
constexpr double kSurfaceDepth = 0.10;
constexpr double kDepthPerPercent = 0.008;
constexpr double kNeutral = 18.0;
constexpr double kSignalTimeout = 0.35;
constexpr double kCraftHalfHeight = 0.04;
constexpr double kTreasureRadius = 0.055;
}

SubmarinePilotGame::SubmarinePilotGame(QWidget* parent) : GameEngine(parent)
{
    enableGlPresentation();
    setMinimumSize(320, 240);
    connect(this, &GameEngine::gamePaused, this, &SubmarinePilotGame::invalidateInput);
}

QString SubmarinePilotGame::gameName() const
{
    return QStringLiteral("Submarine Pilot — Łódź podwodna");
}

void SubmarinePilotGame::initialize()
{
    m_passed = m_treasures = 0;
    m_lives = 3;
    m_progress = m_previousProgress = 0.0;
    m_depth = m_previousDepth = 0.5;
    m_feedback.clear();
    invalidateInput();
    setScore(0);
}

void SubmarinePilotGame::invalidateInput()
{
    m_inputClock.invalidate();
    m_armed = false;
    m_feedback.clear();
    m_force = 0.0;
    m_previousProgress = m_progress;
    m_previousDepth = m_depth;
}

bool SubmarinePilotGame::hasFreshSignal() const
{
    return m_armed && m_inputClock.isValid() &&
        m_inputClock.nsecsElapsed() / 1.0e9 <= kSignalTimeout;
}

bool SubmarinePilotGame::handleInput(double value)
{
    if (!isRunning() || isPaused() || !std::isfinite(value))
        return false;
    if (m_armed && !hasFreshSignal()) invalidateInput();
    m_inputClock.start();
    m_force = qBound(0.0, value, 100.0);
    if (!m_armed && m_force <= kNeutral) {
        m_armed = true;
        m_feedback.clear();
    }
    return true;
}

int SubmarinePilotGame::sector() const
{
    return qMin(5, 1 + m_passed / kGatesPerSector);
}

double SubmarinePilotGame::gateDepth(int gate)
{
    constexpr std::array<double, kTotalGates> centers{
        0.50, 0.32, 0.68, 0.40, 0.62, 0.28, 0.72, 0.44,
        0.30, 0.65, 0.38, 0.74, 0.26, 0.56, 0.70
    };
    return centers[static_cast<std::size_t>(qBound(0, gate, kTotalGates - 1))];
}

double SubmarinePilotGame::gateHalfGap(int gate)
{
    return 0.20 - 0.019 * (qBound(0, gate, kTotalGates - 1) / kGatesPerSector);
}

double SubmarinePilotGame::nextGateDepth() const
{
    return gateDepth(m_passed);
}

double SubmarinePilotGame::nextGateForce() const
{
    return (nextGateDepth() - kSurfaceDepth) / kDepthPerPercent;
}

void SubmarinePilotGame::update(double dt)
{
    if (!isRunning() || isPaused() || !std::isfinite(dt) || dt <= 0.0)
        return;
    if (!hasFreshSignal()) {
        if (m_armed) invalidateInput();
        return;
    }
    dt = qMin(dt, 0.1);
    m_previousDepth = m_depth;
    m_previousProgress = m_progress;

    // Neutral input slows the craft, but loss of input freezes both axes.
    const double targetDepth = kSurfaceDepth + kDepthPerPercent * m_force + 0.07 * m_live.current();
    const double nextDepth = m_depth + (targetDepth - m_depth) *
        (1.0 - std::exp(-5.0 * dt));
    const double speed = m_force <= kNeutral ? 0.15 : 0.32 + 0.035 * (sector() - 1);
    const double nextProgress = m_progress + speed * dt;
    const double gatePosition = static_cast<double>(m_passed + 1);

    // Check the swept crossing of the next gate plane, rather than only the
    // endpoint of a tick. The capped step cannot span two gate planes.
    if (nextProgress < gatePosition) {
        m_depth = nextDepth;
        m_progress = nextProgress;
        return;
    }
    const double fraction = qBound(0.0, (gatePosition - m_progress) /
        (nextProgress - m_progress), 1.0);
    const double crossingDepth = m_depth + (nextDepth - m_depth) * fraction;
    const double error = std::abs(crossingDepth - nextGateDepth());
    const bool clear = error + kCraftHalfHeight <= gateHalfGap(m_passed);
    const bool treasure = clear && error <= kTreasureRadius;
    m_progress = gatePosition;
    m_depth = crossingDepth;
    ++m_passed;
    if (clear) {
        if (treasure) ++m_treasures;
        addScore(treasure ? 150 : 100);
        m_feedback = treasure ? QStringLiteral("Skarb zdobyty!") : QStringLiteral("Przejście bez kolizji");
    } else {
        --m_lives;
        invalidateInput();
        m_feedback = QStringLiteral("Kolizja · utrata życia");
    }

    if (m_passed >= kTotalGates || m_lives <= 0) {
        invalidateInput();
        finishSession(m_lives > 0);
    }
}

void SubmarinePilotGame::render(QPainter& painter)
{
    drawScene(painter, m_progress, m_depth);
}

void SubmarinePilotGame::renderInterpolated(QPainter& painter, double alpha)
{
    alpha = qBound(0.0, alpha, 1.0);
    const auto pose = visual::interpolate(m_previousProgress, m_previousDepth,
        m_progress, m_depth, alpha, vectorWaves());
    drawScene(painter, pose.x, pose.y);
}

void SubmarinePilotGame::paintEvent(QPaintEvent* event)
{
    if (glSceneVisible()) return;
    Q_UNUSED(event);
    QPainter painter(this);
    if (isRunning()) renderMeasured(painter, renderInterpolationAlpha());
    else render(painter);
}

void SubmarinePilotGame::drawScene(QPainter& painter, double progress, double depth)
{
    painter.setRenderHint(QPainter::Antialiasing, graphicsReduction() < 2);
    painter.fillRect(rect(), QColor(8, 39, 68));
    const double w = width(), h = height();
    if (w <= 0 || h <= 0) return;
    const double u = qMin(w / 640.0, h / 480.0);
    const double top = h * 0.20, seaHeight = h * 0.58;
    const double subX = w * 0.23;
    const auto y = [&](double d) { return top + d * seaHeight; };
    painter.save();
    painter.setClipRect(QRectF(0, top, w, seaHeight));
    painter.setPen(Qt::NoPen);
    art::sky(painter, QRectF(0, top, w, seaHeight), QColor(13, 105, 135),
             QColor(7, 34, 73), graphicsReduction());
    drawAtmosphere(painter, Atmosphere::Sea, QRectF(0,top,w,seaHeight),QPointF(subX/w,depth));
    if (graphicsReduction() == 0) {
        // A slower, distant layer stays behind gates and the hull.
        painter.setBrush(QColor(92, 207, 220, 22));
        for (int i = 0; i < 7; ++i) {
            const double x = w * ((i + 1.0 - std::fmod(progress * 0.3, 1.0)) / 5.0);
            QPolygonF ray;
            ray << QPointF(x, top) << QPointF(x + 18*u, top)
                << QPointF(x - 45*u, y(0.85)) << QPointF(x - 115*u, y(0.85));
            painter.drawPolygon(ray);
        }
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(QColor(169,232,244,125), qMax(1.0,u)));
        for (int i = 0; i < 9; ++i) {
            const double age = std::fmod(progress * 1.8 + i / 9.0, 1.0);
            painter.drawEllipse(QPointF(subX - (23 + age*84)*u, y(depth) - age*age*55*u),
                                (1+age*3)*u, (1+age*3)*u);
        }
        painter.setPen(Qt::NoPen);
    }
    if (graphicsReduction() < 2) {
        painter.save();
        painter.setBrush(Qt::NoBrush);
        painter.setClipRect(QRectF(0,top,w,seaHeight),Qt::IntersectClip);
        const double age = std::fmod(progress*1.6,1.0);
        const double current = m_live.current();
        for (int i=0; i<2; ++i) {
            const double phase = std::fmod(age+i*0.5,1.0);
            const double radius = (28+112*phase)*u;
            painter.setPen(QPen(QColor(126,255,229,qRound(125*(1-phase))),1.6));
            const QPointF center(subX,y(depth)+current*radius*0.35);
            painter.drawArc(QRectF(center.x()-radius,center.y()-radius,2*radius,2*radius),
                            -36*16,72*16);
        }
        painter.restore();
    }
    painter.setBrush(QColor(119, 190, 188, 100));
    for (int i = 0; i < 13; ++i) {
        const double x = w * std::fmod(1.0 + ((i*19+3)%37)/37.0 -
            std::fmod(progress * 0.17, 1.0), 1.0);
        const double fy = y(0.15 + ((i*17)%29)/40.0);
        painter.drawEllipse(QRectF(x, fy, 11*u, 4*u));
        QPolygonF tail;
        tail << QPointF(x, fy+2*u) << QPointF(x-5*u, fy-1*u) << QPointF(x-5*u, fy+5*u);
        painter.drawPolygon(tail);
    }

    if (graphicsReduction() < 2) {
        painter.save();
        painter.setPen(Qt::NoPen);
        for (int layer=1;layer<=2;++layer) {
            painter.setBrush(layer==1 ? QColor(20,88,111,125) : QColor(6,47,74,185));
            const double span = w/7.0;
            const double drift = std::fmod(progress*layer*0.19,7.0);
            for (int i=0;i<15;++i) {
                const double r = span*(0.75+0.08*((i%7)*3%5));
                painter.drawEllipse(QPointF((i-drift)*span,top+seaHeight),
                                    r,seaHeight*(0.12-0.035*layer)*(r/span));
            }
        }
        painter.restore();
    }
    // Gates are vertical rock walls with a visible navigable opening. Collision
    // uses their central plane and the same normalized hull clearance.
    for (int i = qMax(0, m_passed - 1); i < qMin(kTotalGates, m_passed + 3); ++i) {
        const double x = subX + (i + 1.0 - progress) * w * 0.52;
        if (x < -15*u || x > w + 15*u) continue;
        const double center = gateDepth(i), half = gateHalfGap(i);
        painter.setBrush(QColor(49, 79, 88));
        painter.drawRect(QRectF(x-8*u, top, 16*u, y(center-half)-top));
        painter.drawRect(QRectF(x-8*u, y(center+half), 16*u, y(1)-y(center+half)));
        painter.setPen(QPen(QColor(150, 203, 184), qMax(1.0,u), Qt::DashLine));
        painter.drawLine(QPointF(x, y(center-half)), QPointF(x, y(center+half)));
        painter.setPen(Qt::NoPen);
        if (i >= m_passed) {
            painter.setBrush(QColor(251, 197, 78));
            const QPointF coin(x, y(center));
            QPolygonF diamond;
            diamond << coin+QPointF(0,-6*u) << coin+QPointF(5*u,0)
                << coin+QPointF(0,6*u) << coin+QPointF(-5*u,0);
            painter.drawPolygon(diamond);
        }
    }
    const double sy = y(depth), hullHeight = 2*kCraftHalfHeight*seaHeight;
    painter.setPen(Qt::NoPen);
    if (graphicsReduction() == 0) {
        painter.setBrush(QColor(126,242,248,45));
        const QPointF beam[] = {{subX+9*u,sy},{subX+103*u,sy-16*u},{subX+103*u,sy+16*u}};
        painter.drawConvexPolygon(beam,3);
        painter.setBrush(QColor(1,17,29,qRound(35+80*qBound(0.0,double(depth),1.0))));
        painter.drawEllipse(QPointF(subX+12*u*(1-depth),top+seaHeight-3*u),
                            (22-6*depth)*u,3*u);
    }
    painter.setBrush(QColor(244, 180, 62));
    painter.drawRoundedRect(QRectF(subX-17*u, sy-hullHeight/2, 34*u, hullHeight), hullHeight/2, hullHeight/2);
    painter.drawRect(QRectF(subX-5*u, sy-hullHeight/2-5*u, 10*u, 6*u));
    painter.setBrush(QColor(171, 235, 243));
    painter.drawEllipse(QPointF(subX+7*u,sy),3*u,3*u);
    painter.restore();

    painter.setPen(Qt::white);
    painter.setFont(QFont(QStringLiteral("Arial"), qMax(10,qRound(13*u)), QFont::Bold));
    drawHud(painter, QRectF(8, 4, w-16, 28*u), Qt::AlignVCenter|Qt::AlignLeft,
        QStringLiteral("SUBMARINE PILOT  •  %1/5  •  Życia %2").arg(sector()).arg(m_lives));
    painter.setFont(QFont(QStringLiteral("Arial"), qMax(9,qRound(11*u))));
    drawHud(painter, QRectF(8, 32*u, w-16, 24*u), Qt::AlignVCenter|Qt::AlignLeft,
        QStringLiteral("Przejścia %1/15  |  Skarby %2  |  Punkty %3").arg(m_passed).arg(m_treasures).arg(getScore()), true);
    const bool active = isRunning() && !isPaused() && hasFreshSignal();
    QString status;
    QString guide = QStringLiteral("Zwiększ nacisk, aby zanurkować");
    if (m_lives <= 0 || m_passed >= kTotalGates) {
        status = m_lives <= 0 ? QStringLiteral("KONIEC WYPRAWY") : QStringLiteral("WYPRAWA UKOŃCZONA");
        guide = QStringLiteral("Skarby: %1/15").arg(m_treasures);
    } else if (!active) {
        status = isPaused() ? QStringLiteral("Pauza") : QStringLiteral("Zwolnij nacisk do 18% lub mniej");
        if (!m_armed && !m_feedback.isEmpty() && !isPaused()) guide = m_feedback;
    } else {
        const double target = controlGuide::depthForce(nextGateForce(), m_live.current(), kDepthPerPercent);
        const double delta = target - m_force;
        const double margin = (gateHalfGap(m_passed) - kCraftHalfHeight) / kDepthPerPercent;
        const int low = qMax(0, int(std::ceil(target - margin)));
        const int high = qMin(100, int(std::floor(target + margin)));
        status = std::abs(delta) <= kTreasureRadius/kDepthPerPercent ? QStringLiteral("Utrzymaj nacisk")
            : delta > 0 ? QStringLiteral("Zwiększ nacisk ↓") : QStringLiteral("Zmniejsz nacisk ↑");
        if (m_progress - m_passed < 0.25 && !m_feedback.isEmpty()) status = m_feedback;
        guide = QStringLiteral("Nacisk %1%  •  Cel %2%  •  Brama %3–%4%")
            .arg(qRound(m_force)).arg(qRound(target)).arg(low).arg(high);
    }
    painter.setPen(QColor(149, 231, 210));
    painter.drawText(QRectF(8, h*0.79, w-16, h*0.09), Qt::AlignCenter|Qt::TextWordWrap,status);
    painter.setPen(Qt::white);
    painter.drawText(QRectF(8, h*0.89, w-16, h*0.10), Qt::AlignCenter|Qt::TextWordWrap,guide);
}

} // namespace games
