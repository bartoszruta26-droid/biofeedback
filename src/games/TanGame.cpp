#include "games/TrackForceGuide.hpp"
#include "games/ArcadeArt.hpp"
#include "games/GameVisualPolicy.hpp"
#include "games/TanGame.hpp"

#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QBrush>
#include <QFont>
#include <QResizeEvent>
#include <QtMath>
#include <cmath>
#include <utility>

namespace games {

namespace {
constexpr double kPi = 3.14159265358979323846;
constexpr double kSampleTimeoutSeconds = 0.35;
constexpr double kCursorTimeConstantSeconds = 0.055;
constexpr double kAsymptoteGuard = 0.10;

double tangentWave(double angle, double sharpness)
{
    // One uninterrupted cycle: tangent-like half, then cotangent-like half.
    // Smooth cross-fades at both hand-offs prevent a target-position jump.
    const double cycle = std::fmod(angle + 2.0 * kPi, 2.0 * kPi);
    const double tangent = std::tanh((2.0 + sharpness) * std::sin(cycle) /
                                     (std::abs(std::cos(cycle)) + 0.20));
    const double cotangent = std::tanh((2.0 + sharpness) * std::cos(cycle) /
                                       (std::abs(std::sin(cycle)) + 0.20));
    const auto blend = [](double from, double to, double t) {
        const double x = qBound(0.0, t, 1.0);
        const double eased = x * x * (3.0 - 2.0 * x);
        return from + (to - from) * eased;
    };
    if (cycle >= kPi - 0.25 && cycle <= kPi + 0.25)
        return blend(tangent, cotangent, (cycle - (kPi - 0.25)) / 0.50);
    if (cycle >= 2.0 * kPi - 0.25)
        return blend(cotangent, tangent, (cycle - (2.0 * kPi - 0.25)) / 0.50);
    if (cycle < 0.25)
        return blend(cotangent, tangent, (cycle + 0.25) / 0.50);
    return cycle < kPi ? tangent : cotangent;
}
}

TanGame::TanGame(QWidget *parent)
    : GameEngine(parent)
    , m_currentForce(0.0)
    , m_calibrationMinimum(0.0)
    , m_calibrationMaximum(100.0)
    , m_lastRawForce(0.0)
    , m_tangentSharpness(0.70)
    , m_targetY(0.0)
    , m_phase(0.0)
    , m_cursorY(0.0)
    , m_isHit(false)
    , m_nearAsymptote(false)
    , m_difficultyLevel(1)
    , m_scrollSpeed(105.0)
    , m_tolerance(42.0)
    , m_frequency(0.0)
    , m_inputAge(1.0)
    , m_scoreFraction(0.0)
    , m_trackingSeconds(0.0)
    , m_sessionSeconds(0.0)
    , m_timeInTarget(0.0)
    , m_accuracyWindowSeconds(0.0)
    , m_accuracyWindowHitSeconds(0.0)
    , m_automaticDifficulty(false)
    , m_combo(0)
    , m_feedbackText(QStringLiteral("Oczekiwanie na sygnał z czujnika"))
{
    enableGlPresentation();
    connect(this, &GameEngine::gamePaused, this, [this]() {
        // Resume requires a new sample, not the force measured before pause.
        m_lastValidInputClock.invalidate();
        m_inputAge = 1.0;
        m_isHit = false;
        m_trackingSeconds = 0.0;
        m_combo = 0;
        m_feedbackText = QStringLiteral("Oczekiwanie na sygnał z czujnika");
    });
}

QString TanGame::gameName() const
{
    return QStringLiteral("Tangent Force Trainer");
}

void TanGame::initialize()
{
    setDifficultyLevel(m_difficultyLevel);
    m_currentForce = 0.0;
    m_targetY = height() * 0.5;
    m_cursorY = height() * 0.5;
    m_phase = 0.0;
    m_isHit = false;
    m_nearAsymptote = false;
    m_inputAge = 1.0;
    m_lastValidInputClock.invalidate();
    m_scoreFraction = 0.0;
    m_trackingSeconds = 0.0;
    m_combo = 0;
    m_sessionSeconds = 0.0;
    m_validSignalSeconds = 0.0;
    m_timeInTarget = 0.0;
    m_accuracyWindowSeconds = 0.0;
    m_accuracyWindowHitSeconds = 0.0;
    m_feedbackText = QStringLiteral("Oczekiwanie na sygnał z czujnika");
    updateSpatialFrequency();
    m_previousPhase = m_phase;
    m_previousCursorY = m_cursorY;
    m_previousTargetY = m_targetY;
}

void TanGame::updateSpatialFrequency()
{
    // Keep the same number of waveform periods and logical scroll speed
    // regardless of the physical pixel dimensions.
    const double w = qMax(1, width());
    const double scaleX = qMax(0.5, w / 640.0);
    m_frequency = kPi * 1.5 / w;
    m_scrollSpeed = (55.0 + m_difficultyLevel * 18.0) * scaleX;
}

void TanGame::setDifficultyLevel(int level)
{
    m_difficultyLevel = qBound(1, level, 5);
    const double scaleY = qMax(0.5, height() / 480.0);
    const double toleranceRatio = 0.25 - (m_difficultyLevel - 1) * 0.012;
    m_tolerance = qBound(40.0 * scaleY,
        static_cast<double>(height()) * toleranceRatio, 145.0 * scaleY);
    updateSpatialFrequency();
    m_isHit = false;
    m_trackingSeconds = 0.0;
    m_combo = 0;
    m_scoreFraction = 0.0;
    m_accuracyWindowSeconds = 0.0;
    m_accuracyWindowHitSeconds = 0.0;
}

int TanGame::getDifficultyLevel() const
{
    return m_difficultyLevel;
}

void TanGame::setForceCalibration(double minimum, double maximum)
{
    if (!std::isfinite(minimum) || !std::isfinite(maximum) || maximum <= minimum ||
        !std::isfinite(maximum - minimum))
        return;
    m_calibrationMinimum = minimum;
    m_calibrationMaximum = maximum;
    m_currentForce = 0.0;
    m_inputAge = 1.0;
    m_lastValidInputClock.invalidate();
    m_trackingSeconds = 0.0;
    m_combo = 0;
    m_feedbackText = QStringLiteral("Kalibracja zmieniona — oczekiwanie na nowy pomiar");
}

double TanGame::forceCalibrationMinimum() const { return m_calibrationMinimum; }
double TanGame::forceCalibrationMaximum() const { return m_calibrationMaximum; }
double TanGame::normalizedForce() const { return m_currentForce; }
void TanGame::setAutomaticDifficulty(bool enabled)
{
    m_automaticDifficulty = enabled;
    m_accuracyWindowSeconds = 0.0;
    m_accuracyWindowHitSeconds = 0.0;
}
bool TanGame::automaticDifficulty() const { return m_automaticDifficulty; }
void TanGame::setTangentSharpness(double sharpness)
{
    if (!std::isfinite(sharpness)) return;
    m_tangentSharpness = qBound(0.25, sharpness, 1.5);
    // Configuration changes invalidate the old presentation endpoints.
    calculateTargetY(width() * 0.72);
    m_previousPhase = m_phase;
    m_previousCursorY = m_cursorY;
    m_previousTargetY = m_targetY;
    refreshScene();
}
double TanGame::tangentSharpness() const { return m_tangentSharpness; }

void TanGame::resizeEvent(QResizeEvent* event)
{
    const int oldHeight = event->oldSize().height();
    const int newHeight = event->size().height();
    if (newHeight > 0) {
        if (oldHeight > 0)
            m_cursorY = newHeight * 0.5 +
                (m_cursorY - oldHeight * 0.5) *
                (static_cast<double>(newHeight) / oldHeight);
        else
            m_cursorY = newHeight * 0.5;
    }
    QWidget::resizeEvent(event);
    updateSpatialFrequency();
    const double scaleY = qMax(0.5, height() / 480.0);
    const double ratio = 0.25 - (m_difficultyLevel - 1) * 0.012;
    m_tolerance = qBound(40.0 * scaleY,
        static_cast<double>(height()) * ratio, 145.0 * scaleY);
    calculateTargetY(width() * 0.72);
    m_previousPhase = m_phase;
    m_previousCursorY = m_cursorY;
    m_previousTargetY = m_targetY;
    refreshScene();
}

bool TanGame::inputStale() const
{
    return !m_lastValidInputClock.isValid() ||
        static_cast<double>(m_lastValidInputClock.nsecsElapsed()) / 1.0e9 > kSampleTimeoutSeconds;
}

void TanGame::updateAutomaticDifficulty(double deltaTime)
{
    if (!m_automaticDifficulty || inputStale())
        return;
    // The tracking window is accumulated once in update(), alongside hit time.
    (void)deltaTime;
    if (m_accuracyWindowSeconds < 12.0)
        return;
    const double ratio = m_accuracyWindowHitSeconds / m_accuracyWindowSeconds;
    if (ratio >= 0.90 && m_difficultyLevel < 5)
        setDifficultyLevel(m_difficultyLevel + 1);
    else if (ratio < 0.35 && m_difficultyLevel > 1)
        setDifficultyLevel(m_difficultyLevel - 1);
    m_accuracyWindowSeconds = 0.0;
    m_accuracyWindowHitSeconds = 0.0;
}

void TanGame::setSerialConnection(std::shared_ptr<sensor::SerialCommunication> serial)
{
    m_serialPort = std::move(serial);
}

void TanGame::disconnectSerial()
{
    m_serialPort.reset();
}

bool TanGame::isSerialConnected() const
{
    return m_serialPort && m_serialPort->isConnected();
}

bool TanGame::handleInput(double value)
{
    if (!std::isfinite(value))
        return false;

    const double span = m_calibrationMaximum - m_calibrationMinimum;
    if (!std::isfinite(span) || span <= 0.0)
        return false;
    // TrainingTab normally provides a percentage. The calibration interval
    // can also be captured from raw force values for a dedicated sensor range.
    const double normalizedForce = (value - m_calibrationMinimum) / span;
    if (!std::isfinite(normalizedForce)) return false;
    m_lastRawForce = value;
    m_currentForce = qBound(0.0, normalizedForce, 1.0);
    m_inputAge = 0.0;
    m_lastValidInputClock.start();
    return true;
}

void TanGame::calculateTargetY(double x)
{
    const double angle = std::remainder(x * m_frequency + m_phase, 2.0 * kPi);
    const double cosine = std::abs(std::cos(angle));
    m_nearAsymptote = cosine < kAsymptoteGuard;

    const double normalized = qBound(-1.0, tangentWave(angle, m_tangentSharpness), 1.0);
    const double amplitude = static_cast<double>(height()) * 0.38;
    const double centerY = static_cast<double>(height()) * 0.5;
    m_targetY = centerY - normalized * amplitude;
}

void TanGame::update(double deltaTime)
{
    if (!isRunning() || isPaused() || width() <= 0 || height() <= 0 ||
        !std::isfinite(deltaTime) || deltaTime <= 0.0)
        return;

    const double dt = qMin(deltaTime, 0.1);
    m_previousPhase = m_phase;
    m_previousCursorY = m_cursorY;
    m_previousTargetY = m_targetY;
    updateSpatialFrequency();
    m_phase = std::remainder(
        m_phase - m_scrollSpeed * m_frequency * dt * (1.0 - 0.38 * surge()), 2.0 * kPi);
    m_inputAge = m_lastValidInputClock.isValid()
        ? static_cast<double>(m_lastValidInputClock.nsecsElapsed()) / 1.0e9 : 1.0;
    m_sessionSeconds += dt;

    const double h = static_cast<double>(height());
    const double w = static_cast<double>(width());
    const double gateX = w * 0.72;
    calculateTargetY(gateX);

    const double desiredY = h * (1.0 - m_currentForce);
    const double alpha = 1.0 - std::exp(-dt / kCursorTimeConstantSeconds);
    m_cursorY += (desiredY - m_cursorY) * alpha;

    if (inputStale()) {
        m_isHit = false;
        m_trackingSeconds = 0.0;
        m_combo = 0;
        m_feedbackText = QStringLiteral("Brak aktualnego sygnału — sprawdź czujnik");
        return;
    }

    m_validSignalSeconds += dt;
    // A bounded periodic tangent/cotangent track keeps the input cursor and
    // scoring active through the former asymptote transition.

    const double distance = std::abs(m_cursorY - m_targetY);
    m_isHit = distance <= m_tolerance;

    m_accuracyWindowSeconds += dt;
    if (m_isHit) {
        m_accuracyWindowHitSeconds += dt;
        m_timeInTarget += dt;
        m_trackingSeconds += dt;
        m_combo = qMin(5, 1 + static_cast<int>(m_trackingSeconds / 2.0));
        const double accuracy = qBound(
            0.0, 1.0 - distance / m_tolerance, 1.0);
        const double pointsPerSecond = 2.0 + 4.0 * accuracy + 0.5 * m_combo;
        m_scoreFraction += pointsPerSecond * dt;
        const int earned = static_cast<int>(m_scoreFraction);
        if (earned > 0) {
            addScore(earned);
            m_scoreFraction -= earned;
        }
        m_feedbackText = QStringLiteral("Dobrze — utrzymaj siłę  •  dokładność %1%")
            .arg(qRound(accuracy * 100.0));
        updateAutomaticDifficulty(dt);
    } else {
        m_trackingSeconds = 0.0;
        m_combo = 0;
        m_feedbackText = m_cursorY > m_targetY
            ? QStringLiteral("Zwiększ siłę")
            : QStringLiteral("Zmniejsz siłę");
        updateAutomaticDifficulty(dt);
    }
}

void TanGame::renderInterpolated(QPainter& painter, double alpha)
{
    alpha = qBound(0.0, alpha, 1.0);
    const double phase = m_phase, cursor = m_cursorY, target = m_targetY;
    // Interpolate the shortest angular displacement, not the numerical jump
    // between opposite representations of the same circular boundary.
    const double phaseDelta = std::remainder(phase - m_previousPhase, 2.0 * kPi);
    m_phase = std::remainder(m_previousPhase + phaseDelta * alpha, 2.0 * kPi);
    m_cursorY = m_previousCursorY + (cursor - m_previousCursorY) * alpha;
    m_targetY = m_previousTargetY + (target - m_previousTargetY) * alpha;
    render(painter);
    m_phase = phase; m_cursorY = cursor; m_targetY = target;
}

void TanGame::render(QPainter& painter)
{
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, graphicsReduction() < 2);

    const int w = width();
    const int h = height();
    if (w <= 0 || h <= 0) {
        painter.restore();
        return;
    }

    const double widthD = static_cast<double>(w);
    const double heightD = static_cast<double>(h);
    const double centerY = heightD * 0.5;
    const double amplitude = heightD * 0.38;
    const double gateX = widthD * 0.72;

    drawBackdrop(painter, QStringLiteral("TanGame"), [&](QPainter& layer) {
        art::sky(layer, rect(), QColor(18, 20, 35), QColor(35, 29, 59), graphicsReduction());

        layer.setPen(QPen(QColor(48, 58, 78), 1, Qt::DotLine));
        for (int i = 1; i < 4; ++i) {
            const int y = h * i / 4;
            layer.drawLine(0, y, w, y);
        }
        layer.setPen(QPen(QColor(78, 91, 112), 1));
        layer.drawLine(0, h / 2, w, h / 2);
    });
    drawAtmosphere(painter, Atmosphere::Quiet,rect(),QPointF(.5,.4+.2*m_cursorY/qMax(1,height())));
    QPainterPath tangentPath;
    bool hasPrevious = false;
    m_waveSamples.resize(w + 1);
    for (int x = 0; x <= w; ++x) {
        const double angle = std::remainder(
            static_cast<double>(x) * m_frequency + m_phase, 2.0 * kPi);
        const double normalized = qBound(-1.0, tangentWave(angle, m_tangentSharpness), 1.0);
        m_waveSamples[x] = normalized;
    }
    visual::mapWave(m_waveSamples.data(), w + 1, centerY, -amplitude, vectorWaves());
    for (int x = 0; x <= w; ++x) {
        const double y = m_waveSamples[x];

        // The bounded cyclic curve is continuous across former asymptotes.
        if (!hasPrevious) tangentPath.moveTo(x, y);
        else tangentPath.lineTo(x, y);
        hasPrevious = true;
    }

    painter.setPen(QPen(getDifficultyColor(), 3.0, Qt::SolidLine,
                        Qt::RoundCap, Qt::RoundJoin));
    painter.setBrush(Qt::NoBrush);
    painter.drawPath(tangentPath);

    // A visible gate is not proof of scoring eligibility: distinguish
    // missing input and the existing asymptote exclusion.
    const bool stale = inputStale();
    const QColor band = stale ? QColor(150, 155, 170, 70)
        : (m_nearAsymptote ? QColor(240, 175, 70, 95) : QColor(55, 215, 145, 95));
    painter.setPen(Qt::NoPen);
    painter.setBrush(band);
    painter.drawRect(QRectF(gateX - 20.0, m_targetY - m_tolerance, 40.0, 2.0 * m_tolerance));
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(QColor(230, 238, 248, 150), 1.5, Qt::DashLine));
    painter.drawLine(QPointF(gateX, 0), QPointF(gateX, heightD));
    painter.setPen(QPen(stale ? QColor(155, 160, 175) :
        (m_nearAsymptote ? QColor(255, 190, 85) : QColor(125, 245, 190)), 1.5, Qt::DashLine));
    painter.drawLine(QPointF(gateX - 22, m_targetY - m_tolerance),
                     QPointF(gateX + 22, m_targetY - m_tolerance));
    painter.drawLine(QPointF(gateX - 22, m_targetY + m_tolerance),
                     QPointF(gateX + 22, m_targetY + m_tolerance));

    const QColor cursorColor = stale ? QColor(145, 155, 170)
        : (m_nearAsymptote ? QColor(255, 190, 85)
                           : (m_isHit ? QColor(75, 235, 155) : QColor(75, 205, 245)));
    painter.setPen(QPen(QColor(cursorColor.red(), cursorColor.green(),
                               cursorColor.blue(), 105), 1));
    painter.drawLine(QPointF(0, m_cursorY), QPointF(widthD, m_cursorY));
    painter.setBrush(cursorColor);
    painter.setPen(QPen(Qt::white, 2));
    if (graphicsReduction() == 0)
        art::glow(painter, QPointF(gateX, m_cursorY), 28, QColor(101, 223, 255, 150));
    // Keep the high-contrast rim and the original status colour.
    if (drawGpuObject(painter,QPointF(gateX,m_cursorY),10,cursorColor,false))
        painter.setBrush(Qt::NoBrush);
    painter.drawEllipse(QPointF(gateX, m_cursorY), 10, 10);
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(QColor(255, 255, 255, 190), 1.5));
    painter.drawEllipse(QPointF(gateX, m_targetY), 7, 7);

    const int margin = qMax(14, w / 80);
    painter.setPen(Qt::white);
    painter.setFont(QFont(QStringLiteral("Arial"), qMax(12, h / 34), QFont::Bold));
    drawHud(painter, QRect(margin, margin, w - 2 * margin, 34),
        Qt::AlignLeft | Qt::AlignVCenter,
        QStringLiteral("TANGENS FORCE  •  POZIOM %1").arg(m_difficultyLevel));

    painter.setFont(QFont(QStringLiteral("Arial"), qMax(11, h / 42), QFont::DemiBold));
    painter.setPen(stale ? QColor(255, 190, 90)
        : (m_nearAsymptote ? QColor(255, 190, 90)
                           : (m_isHit ? QColor(90, 245, 165) : QColor(255, 205, 105))));
    drawHud(painter, QRect(margin, margin + 38, w - 2 * margin, 30),
                     Qt::AlignLeft | Qt::AlignVCenter,
            (stale || !isRunning() || isPaused()) ? m_feedbackText :
            track::prompt(m_currentForce, m_targetY, m_tolerance, h, m_cursorY, m_feedbackText), true);

    painter.setPen(QColor(210, 220, 235));
    painter.setFont(QFont(QStringLiteral("Arial"), qMax(10, h / 52)));
    const QString targetAccuracy = m_validSignalSeconds > 0.0
        ? QString::number(qRound(100.0 * m_timeInTarget / m_validSignalSeconds)) + QStringLiteral("%")
        : QStringLiteral("—");
    const int coveragePercent = m_sessionSeconds > 0.0
        ? qRound(100.0 * m_validSignalSeconds / m_sessionSeconds) : 0;
    painter.drawText(QRect(margin, h - 78, w - 2 * margin, 22),
        Qt::AlignLeft | Qt::AlignVCenter,
        QStringLiteral("Siła: %1    Wynik: %2    Seria: x%3    Cel: %4    Pokrycie: %5%")
            .arg(inputStale() ? QStringLiteral("—") : QString::number(qRound(m_currentForce * 100.0)) + QStringLiteral("%"))
            .arg(getScore()).arg(m_combo).arg(targetAccuracy).arg(coveragePercent));
    painter.drawText(QRect(margin, h - 52, w - 2 * margin, 20),
        Qt::AlignLeft | Qt::AlignVCenter,
        QStringLiteral("Trudność: +/- | Auto: A | Kalibracja: [ minimum, ] maksimum | Ostrość: , / . (%1)")
            .arg(m_tangentSharpness, 0, 'f', 2));

    const int meterW = qMax(12, qMin(22, w / 45));
    const int meterX = w - margin - meterW;
    const int meterY = margin + 8;
    const int meterH = qMax(80, h - 2 * margin - 92);
    painter.setPen(QPen(QColor(180, 195, 215), 1));
    painter.setBrush(QColor(28, 39, 54));
    painter.drawRoundedRect(QRect(meterX, meterY, meterW, meterH), 5, 5);
    // An expired sample is unavailable, not a current measured force.
    const int fillH = stale ? 0 : static_cast<int>(m_currentForce * meterH);
    if (fillH > 2) {
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(245, 190, 75));
        painter.drawRoundedRect(QRect(meterX + 2, meterY + meterH - fillH,
                                      meterW - 4, fillH - 2), 3, 3);
    }

    painter.restore();
}

QColor TanGame::getDifficultyColor() const
{
    switch (m_difficultyLevel) {
        case 1: return QColor(90, 220, 150);
        case 2: return QColor(75, 205, 210);
        case 3: return QColor(240, 205, 90);
        case 4: return QColor(245, 155, 85);
        default: return QColor(245, 105, 105);
    }
}

} // namespace games
