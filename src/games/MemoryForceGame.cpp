#include "games/MemoryForceGame.hpp"

#include <QPainter>
#include <QPaintEvent>
#include <QFont>
#include <cmath>

namespace games {
namespace {
constexpr int kRounds = 5;
constexpr double kNeutral = 18.0;
constexpr double kTrigger = 22.0;
constexpr double kTimeout = 0.35;
constexpr double kMinimumShort = 0.12;
constexpr double kMaximumShort = 0.45;
constexpr double kMinimumLong = 0.65;
constexpr double kMaximumLong = 1.10;

// Non-overlapping bands avoid silently treating an ambiguous impulse as valid.
int forceBand(double peak)
{
    if (peak >= 25.0 && peak <= 40.0) return 0;
    if (peak >= 45.0 && peak <= 60.0) return 1;
    if (peak >= 65.0 && peak <= 80.0) return 2;
    return -1;
}

QColor bandColor(int band)
{
    switch (band) {
    case 0: return QColor(77, 201, 160);
    case 1: return QColor(243, 181, 73);
    default: return QColor(126, 158, 247);
    }
}

QString bandLabel(int band)
{
    switch (band) {
    case 0: return QStringLiteral("25–40%");
    case 1: return QStringLiteral("45–60%");
    default: return QStringLiteral("65–80%");
    }
}
}

MemoryForceGame::MemoryForceGame(QWidget* parent) : GameEngine(parent)
{
    enableGlPresentation();
    m_bufferEdges = true;
    setMinimumSize(320, 240);
    connect(this, &GameEngine::gamePaused, this, &MemoryForceGame::invalidateInput);
}

QString MemoryForceGame::gameName() const
{
    return QStringLiteral("Memory Force — Pamięć sekwencji");
}

void MemoryForceGame::initialize()
{
    m_round = m_recalled = 0;
    m_lives = 3;
    m_feedback.clear();
    m_phase = Phase::AwaitNeutral;
    invalidateInput();
    setScore(0);
}

int MemoryForceGame::symbol(int round, int index)
{
    // Each code is 2 * force band + duration (0 short, 1 long).
    static constexpr int sequences[kRounds][6] = {
        {0, 3, 0, 0, 0, 0},
        {2, 5, 1, 0, 0, 0},
        {4, 1, 3, 2, 0, 0},
        {1, 4, 2, 5, 0, 0},
        {3, 0, 5, 2, 1, 4}
    };
    return sequences[qBound(0, round, kRounds - 1)][qBound(0, index, 5)];
}

double MemoryForceGame::previewBeat() const
{
    return 1.05 - 0.06 * m_round;
}

bool MemoryForceGame::hasFreshSignal() const
{
    return m_phase != Phase::AwaitNeutral && m_phase != Phase::Completed &&
        m_inputClock.isValid() && m_inputClock.nsecsElapsed() / 1.0e9 <= kTimeout;
}

void MemoryForceGame::invalidateInput()
{
    m_inputClock.invalidate();
    m_ready = m_pulse = false;
    m_force = m_peak = m_pulseTime = 0.0;
    m_previewTime = m_previousPreviewTime = 0.0;
    if (m_phase != Phase::Completed) {
        if (m_phase != Phase::AwaitNeutral) m_feedback.clear();
        m_phase = Phase::AwaitNeutral;
        m_recalled = 0;
    }
}

bool MemoryForceGame::handleInput(double value)
{
    if (!isRunning() || isPaused() || !std::isfinite(value))
        return false;
    if (m_phase == Phase::Completed) return false;
    // A long gap invalidates only an active stream. AwaitNeutral deliberately
    // accepts a neutral first sample to rearm the preview after a disconnect.
    if (m_inputClock.isValid() && !hasFreshSignal()) invalidateInput();
    m_inputClock.start();
    m_force = qBound(0.0, value, 100.0);

    if (m_phase == Phase::AwaitNeutral) {
        if (m_force <= kNeutral) {
            m_phase = Phase::Preview;
            m_feedback.clear();
        }
        return true;
    }
    if (m_phase == Phase::Preview) return true;

    if (m_pulse) {
        m_peak = qMax(m_peak, m_force);
        if (m_force <= kNeutral) finishPulse();
    } else if (m_force <= kNeutral) {
        m_ready = true;
    } else if (m_ready && m_force >= kTrigger) {
        m_ready = false;
        m_pulse = true;
        beginGesture();
        m_peak = m_force;
        m_pulseTime = 0.0;
    }
    return true;
}

void MemoryForceGame::rejectPulse()
{
    --m_lives;
    if (m_lives == 0) m_phase = Phase::Completed;
    invalidateInput();
    m_feedback = QStringLiteral("Błędny impuls. Zwolnij nacisk i powtórz sekwencję.");
    if (m_lives == 0) finishSession(false);
}

void MemoryForceGame::finishPulse()
{
    m_pulseTime = gestureSeconds(m_pulseTime);
    const int band = forceBand(m_peak);
    const int duration = m_pulseTime >= kMinimumShort && m_pulseTime <= kMaximumShort ? 0 :
        m_pulseTime >= kMinimumLong && m_pulseTime <= kMaximumLong ? 1 : -1;
    m_pulse = false;
    m_ready = true;
    if (band < 0 || duration < 0 || 2 * band + duration != symbol(m_round, m_recalled)) {
        rejectPulse();
        return;
    }
    ++m_recalled;
    m_feedback = QStringLiteral("Zgadza się!");
    if (m_recalled != sequenceLength()) return;

    // Award only completed sequences: a retry cannot farm partial points.
    addScore(100 * sequenceLength());
    if (m_round == kRounds - 1) {
        m_phase = Phase::Completed;
        m_feedback = QStringLiteral("Wszystkie sekwencje ukończone");
        invalidateInput();
        finishSession(true);
        return;
    }
    ++m_round;
    invalidateInput();
}

void MemoryForceGame::update(double dt)
{
    if (!isRunning() || isPaused() || !std::isfinite(dt) || dt <= 0.0)
        return;
    if (!hasFreshSignal()) {
        invalidateInput();
        return;
    }
    dt = qMin(dt, 0.1);
    m_previousPreviewTime = m_previewTime;
    if (m_phase == Phase::Preview) {
        m_previewTime += dt * (1.0 + 0.12 * surge());
        if (m_previewTime >= previewBeat() * sequenceLength()) {
            m_phase = Phase::Recall;
            m_ready = m_force <= kNeutral;
            m_feedback = QStringLiteral("Odtwórz sekwencję");
        }
    } else if (m_phase == Phase::Recall && m_pulse) {
        m_pulseTime += dt;
        if (m_pulseTime > kMaximumLong + 0.10)
            rejectPulse();
    }
}

void MemoryForceGame::render(QPainter& painter)
{
    drawScene(painter, m_previewTime);
}

void MemoryForceGame::renderInterpolated(QPainter& painter, double alpha)
{
    alpha = qBound(0.0, alpha, 1.0);
    drawScene(painter, m_previousPreviewTime + (m_previewTime - m_previousPreviewTime) * alpha);
}

void MemoryForceGame::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event);
    QPainter painter(this);
    if (isRunning()) renderMeasured(painter, renderInterpolationAlpha());
    else render(painter);
}

void MemoryForceGame::drawScene(QPainter& painter, double previewTime)
{
    painter.setRenderHint(QPainter::Antialiasing, graphicsReduction() < 2);
    painter.fillRect(rect(), QColor(19, 24, 42));
    const double w = width(), h = height();
    if (w <= 0 || h <= 0) return;
    const double u = qMin(w / 640.0, h / 480.0);
    painter.setFont(QFont(QStringLiteral("Arial"), qMax(10, qRound(15*u)), QFont::Bold));
    painter.setPen(Qt::white);
    painter.drawText(QRectF(8, h*.02, w-16, h*.09), Qt::AlignCenter,
        QStringLiteral("MEMORY FORCE  •  Runda %1/5  •  Życia %2").arg(m_round+1).arg(m_lives));
    painter.setFont(QFont(QStringLiteral("Arial"), qMax(9, qRound(11*u))));
    painter.drawText(QRectF(8, h*.11, w-16, h*.06), Qt::AlignCenter,
        QStringLiteral("Punkty: %1  |  Zapamiętane: %2/%3").arg(getScore()).arg(m_recalled).arg(sequenceLength()));

    const int visible = m_phase == Phase::Preview ?
        qBound(0, static_cast<int>(previewTime / previewBeat()), sequenceLength()-1) : -1;
    const bool lit = visible >= 0 && std::fmod(previewTime, previewBeat()) < previewBeat() * .74;
    const int code = lit ? symbol(m_round, visible) : -1;
    const double gap = w*.025, tileWidth = (w*.90 - 2*gap) / 3.0;
    for (int band=0; band<3; ++band) {
        const QRectF tile(w*.05 + band*(tileWidth+gap), h*.24, tileWidth, h*.32);
        const QColor c = bandColor(band);
        painter.setBrush(code >= 0 && code/2 == band ? c : QColor(37, 45, 68));
        painter.setPen(QPen(c, qMax(1.0, 2*u)));
        painter.drawRoundedRect(tile, 8*u, 8*u);
        painter.setPen(code >= 0 && code/2 == band ? QColor(20,25,40) : Qt::white);
        painter.drawText(QRectF(tile.left(),tile.top()+tile.height()*.10,tile.width(),tile.height()*.30),
            Qt::AlignCenter, bandLabel(band));
        painter.drawText(QRectF(tile.left(),tile.top()+tile.height()*.48,tile.width(),tile.height()*.38),
            Qt::AlignCenter, code >= 0 && code/2 == band ?
                (code%2 ? QStringLiteral("DŁUGI") : QStringLiteral("KRÓTKI")) : QStringLiteral("—"));
    }

    for (int i=0; i<sequenceLength(); ++i) {
        const double step = w*.72 / sequenceLength();
        const QRectF dot(w*.14 + i*step, h*.60, step*.78, h*.035);
        painter.setPen(Qt::NoPen);
        painter.setBrush(i<m_recalled ? QColor(77,201,160) :
            (i==visible ? QColor(243,181,73) : QColor(62,74,99)));
        painter.drawRoundedRect(dot, 3*u, 3*u);
    }
    const QRectF meter(w*.14,h*.70,w*.72,h*.04);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(48,57,79));
    painter.drawRoundedRect(meter, 3*u, 3*u);
    painter.setBrush(QColor(126,158,247));
    painter.drawRoundedRect(QRectF(meter.left(),meter.top(),meter.width()*m_force/100.0,meter.height()),3*u,3*u);

    QString status;
    if (m_phase == Phase::Completed)
        status = m_lives > 0 ? QStringLiteral("WYGRANA — wszystkie rundy") : QStringLiteral("KONIEC GRY");
    else if (!hasFreshSignal())
        status = m_feedback.isEmpty() ? QStringLiteral("Zwolnij nacisk do 18%, aby rozpocząć pokaz") : m_feedback;
    else if (m_phase == Phase::Preview) status = QStringLiteral("ZAPAMIĘTAJ — siła i czas");
    else if (m_pulse) {
        const auto hint = m_pulseTime < kMinimumShort ? QStringLiteral("Trzymaj") :
            m_pulseTime <= kMaximumShort ? QStringLiteral("Krótki") :
            m_pulseTime < kMinimumLong ? QStringLiteral("Trzymaj do długiego") :
            m_pulseTime <= kMaximumLong ? QStringLiteral("Długi") : QStringLiteral("Za długo");
        status = QStringLiteral("%1%  •  %2 s  •  %3").arg(qRound(m_peak)).arg(m_pulseTime, 0, 'f', 2).arg(hint);
    } else status = m_feedback;
    painter.setPen(QColor(204,222,247));
    painter.drawText(QRectF(8,h*.77,w-16,h*.10), Qt::AlignCenter|Qt::TextWordWrap,status);
    painter.setPen(Qt::white);
    painter.drawText(QRectF(8,h*.88,w-16,h*.11), Qt::AlignCenter|Qt::TextWordWrap,
        QStringLiteral("Krótki: 0,12–0,45 s  •  Długi: 0,65–1,10 s  •  Zwolnij do 18%"));
}

} // namespace games
