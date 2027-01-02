#include "tab/MeasurementTab.hpp"
#include "gui/NavigationStyle.hpp"
#include "gui/ConfirmationDialog.hpp"
#include "tab/MeasurementCsv.hpp"
#include "tab/MeasurementJson.hpp"
#include "tab/MeasurementView.hpp"
#include <QScopedValueRollback>
#include <utility>
#include <chrono>
#include <vector>
#include "measurement/Units.hpp"
#include "core/RuntimePaths.hpp"
#include "sensor/SerialCommunication.hpp"
#include "tab/SampleJournalWriter.hpp"
#include <QFileInfo>
#include <QSaveFile>
#include <QTextStream>
#include <QDateTime>
#include <QRandomGenerator>
#include <QFileDialog>
#include <QMessageBox>
#include <QSignalBlocker>
#include <QToolButton>
#include <QMenu>
#include <QAction>
#include <QKeySequence>
#include <QPainter>
#include <QPainterPath>
#include <QPolygon>
#include <QPen>
#include <QBrush>
#include <QFont>
#include <QFontMetrics>
#include <algorithm>
#include <cmath>
#include <QMap>
#include <QSet>
#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QJsonParseError>
#include "sensor/CalibrationProfile.hpp"
#include <QScrollArea>
#include <QSplitter>
#include <QResizeEvent>
#include <QShowEvent>
#include <QHideEvent>
#include <QTimer>
#include <memory>
#include <iostream>
#include <limits>
#ifdef Q_OS_UNIX
#include <unistd.h>
#endif

namespace {

// Match the existing TrainingTab host-side freshness policy. This is an
// engineering watchdog budget, not a clinically validated timing limit.
constexpr std::uint64_t MaximumSerialFrameAgeNs = 250000000ULL;

std::uint64_t monotonicNowNs()
{
    return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count());
}

bool freshSerialFrame(std::uint64_t arrivalNs, std::uint64_t nowNs)
{
    return arrivalNs != 0 && arrivalNs <= nowNs &&
           nowNs - arrivalNs < MaximumSerialFrameAgeNs;
}

class ProportionalWorkspaceSplitter final : public QSplitter {
public:
    explicit ProportionalWorkspaceSplitter(QWidget* parent = nullptr)
        : QSplitter(Qt::Horizontal, parent) {}

protected:
    void resizeEvent(QResizeEvent* event) override
    {
        QSplitter::resizeEvent(event);
        const int availableWidth = width() - handleWidth();
        if (availableWidth > 0 && count() == 2) {
            const int visualWidth = availableWidth * 89 / 100;
            setSizes({visualWidth, availableWidth - visualWidth});
        }
    }
};

} // namespace

namespace tab {

// ============================================================================
// TrendsPlotWidget - Implementacja
// ============================================================================

TrendsPlotWidget::TrendsPlotWidget(QWidget *parent)
    : QWidget(parent)
    , m_maxForce(100.0)
{
    setMinimumHeight(250);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

void TrendsPlotWidget::setData(const QVector<double>& dates, const QVector<double>& avgForces, 
                                const QVector<double>& maxForces)
{
    m_dates = dates;
    m_avgForces = avgForces;
    m_maxForces = maxForces;
    
    // Include finite values from both series; zero is a meaningful baseline.
    m_minForce = 0.0;
    m_maxForce = 0.0;
    for (const auto* values : {&m_avgForces, &m_maxForces}) {
        for (int i = 0; i < m_dates.size() && i < values->size(); ++i) {
            const double force = values->at(i);
            if (!std::isfinite(force)) continue;
            m_minForce = qMin(m_minForce, force);
            m_maxForce = qMax(m_maxForce, force);
        }
    }
    if (m_maxForce == m_minForce) m_maxForce = 1.0;
    // Leave headroom without overflowing extreme finite input.
    if (std::abs(m_minForce) <= std::numeric_limits<double>::max() / 1.2) m_minForce *= 1.2;
    if (m_maxForce <= std::numeric_limits<double>::max() / 1.2) m_maxForce *= 1.2;
    
    update();
}

void TrendsPlotWidget::clearData()
{
    m_dates.clear();
    m_avgForces.clear();
    m_maxForces.clear();
    m_minForce = 0.0;
    m_maxForce = 5.0;
    update();
}

void TrendsPlotWidget::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.fillRect(rect(), Qt::white);
    painter.setFont(QFont("Arial", 7));

    const int margin = 50;
    const QRectF area(margin, margin, width() - 2 * margin, height() - 2 * margin);
    if (area.width() <= 0.0 || area.height() <= 0.0) return;
    painter.fillRect(area, QColor(245, 248, 255));
    const QColor averageColor(0, 85, 170), maximumColor(165, 40, 35);
    painter.setPen(Qt::black);
    painter.drawText(QRectF(0, area.bottom() + 8.0, width(), 24.0),
                     Qt::AlignCenter, tr("Kolejne serie (według tabeli)"));

    const int count = static_cast<int>(m_dates.size());
    const auto hasValue = [count](const QVector<double>& values) {
        for (int i = 0; i < count && i < values.size(); ++i)
            if (std::isfinite(values.at(i))) return true;
        return false;
    };
    if (!hasValue(m_avgForces) && !hasValue(m_maxForces)) {
        painter.drawText(area, Qt::AlignCenter, tr("Brak wartości do wyświetlenia"));
        return;
    }

    // Normalize before subtraction so even opposite large finite values
    // cannot overflow the displayed span.
    const double scale = qMax(std::abs(m_minForce), std::abs(m_maxForce));
    const double lo = m_minForce / scale, hi = m_maxForce / scale;
    const double span = hi - lo;
    if (!std::isfinite(span) || span <= 0.0) return;
    for (int i = 0; i <= 5; ++i) {
        const double fraction = i / 5.0;
        const double y = area.bottom() - fraction * area.height();
        const double value = (i == 5 ? hi : lo + fraction * span) * scale;
        painter.setPen(QPen(QColor(200, 200, 200), 1, Qt::DashLine));
        painter.drawLine(QPointF(area.left(), y), QPointF(area.right(), y));
        painter.setPen(Qt::black);
        const QString label = QString::number(value, 'g', 4);
        painter.drawText(QRectF(2.0, y - 9.0, margin - 6.0, 18.0),
                         Qt::AlignRight | Qt::AlignVCenter,
                         painter.fontMetrics().elidedText(label, Qt::ElideLeft, margin - 6));
    }
    painter.setPen(QPen(Qt::black, 1));
    painter.drawLine(area.topLeft(), area.bottomLeft());
    painter.drawLine(area.bottomLeft(), area.bottomRight());

    const auto drawSeries = [&](const QVector<double>& values, const QColor& color, bool average) {
        const auto valid = [&](int i) { return i >= 0 && i < count &&
            i < values.size() && std::isfinite(values.at(i)); };
        const auto point = [&](int i) {
            const double x = count == 1 ? 0.5 : i / static_cast<double>(count - 1);
            const double y = (values.at(i) / scale - lo) / span;
            return QPointF(area.left() + x * area.width(),
                           area.bottom() - qBound(0.0, y, 1.0) * area.height());
        };
        painter.setPen(QPen(color, 2, average ? Qt::SolidLine : Qt::DotLine));
        // Reuse a projected endpoint only within a contiguous run of finite values.
        QPointF previousPoint;
        bool havePreviousPoint = false;
        bool previousValid = valid(0);
        for (int i = 1; i < count && i < values.size(); ++i) {
            const bool currentValid = valid(i);
            if (previousValid && currentValid) {
                if (!havePreviousPoint) previousPoint = point(i - 1);
                const QPointF currentPoint = point(i);
                painter.drawLine(previousPoint, currentPoint);
                previousPoint = currentPoint;
                havePreviousPoint = true;
            } else {
                havePreviousPoint = false;
            }
            previousValid = currentValid;
        }
        painter.setPen(Qt::NoPen);
        painter.setBrush(color);
        for (int i = 0; i < count; ++i) {
            if (!valid(i)) continue;
            if (average) painter.drawEllipse(point(i), 3.5, 3.5);
            else {
                const QPointF p = point(i);
                painter.drawRect(QRectF(p.x() - 3.0, p.y() - 3.0, 6.0, 6.0));
            }
        }
    };
    drawSeries(m_maxForces, maximumColor, false);
    drawSeries(m_avgForces, averageColor, true);

    // Keep the legend outside the data area, with shape as well as color.
    painter.setFont(QFont("Arial", 7, QFont::Bold));
    painter.setPen(Qt::NoPen);
    painter.setBrush(averageColor);
    painter.drawEllipse(QPointF(area.left() + 4.0, 12.0), 3.5, 3.5);
    painter.setPen(averageColor);
    painter.drawText(QRectF(area.left() + 14.0, 2.0, area.width() - 14.0, 20.0),
                     Qt::AlignLeft | Qt::AlignVCenter, tr("Średni szczyt [N]"));
    painter.setPen(Qt::NoPen);
    painter.setBrush(maximumColor);
    painter.drawRect(QRectF(area.left() + 1.0, 29.0, 6.0, 6.0));
    painter.setPen(maximumColor);
    painter.drawText(QRectF(area.left() + 14.0, 22.0, area.width() - 14.0, 20.0),
                     Qt::AlignLeft | Qt::AlignVCenter, tr("Maksymalny szczyt [N]"));
}

// ============================================================================
// ForcePlotWidget - Implementacja
// ============================================================================

ForcePlotWidget::ForcePlotWidget(QWidget *parent)
    : QWidget(parent)
    , m_targetForce(50.0)
    , m_maxTimeWindow(10.0)
    , m_maxForce(5.0)
    , m_maxObservedForce(0.0)
    , m_minObservedForce(0.0)
    , m_unit(ForceUnit::Newtons)
{
    m_repaintTimer.setSingleShot(false);
    m_repaintTimer.setTimerType(Qt::PreciseTimer);
    m_repaintTimer.setInterval(8); // 120 Hz presentation cadence; acquisition remains 80 SPS
    connect(&m_repaintTimer, &QTimer::timeout, this, [this] {
        // Stop repainting after the stream goes idle; while active, each frame
        // evaluates a shape-preserving interpolant on a 120 Hz time grid.
        if (!isVisible() || !m_lastSampleArrival.isValid() || m_lastSampleArrival.elapsed() > 250) {
            m_repaintTimer.stop();
            return;
        }
        update();
    });

    setMinimumHeight(280);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}

void ForcePlotWidget::scheduleRepaint()
{
    // Hidden pages still collect all samples and update their extrema.
    // Only the presentation clock is suspended.
    if (isVisible() && !m_repaintTimer.isActive())
        m_repaintTimer.start();
}

void ForcePlotWidget::hideEvent(QHideEvent *event)
{
    m_repaintTimer.stop();
    QWidget::hideEvent(event);
}

void ForcePlotWidget::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    update();
    if (m_lastSampleArrival.isValid() && m_lastSampleArrival.elapsed() <= 250)
        scheduleRepaint();
}

void ForcePlotWidget::setUnit(ForceUnit unit)
{
    m_unit = unit;
    update();
}

QString ForcePlotWidget::getUnitLabel() const
{
    switch (m_unit) {
        case ForceUnit::Kilograms: return "kgf";
        case ForceUnit::Raw: return "ADC";
        default: return "N";
    }
}

void ForcePlotWidget::addSample(double force, double time)
{
    if (!std::isfinite(force) || !std::isfinite(time) || m_maxTimeWindow <= 0.0)
        return;

    // The live trace is ordered by the session clock. Reject a clock regression
    // instead of drawing a backwards segment or corrupting the visible window.
    if (!m_times.empty() && time < m_times.back())
        return;

    // Legacy firmware can repeat or omit device timestamps. Preserve every
    // accepted sample and keep the display clock strictly increasing.
    if (!m_times.empty() && time <= m_times.back())
        time = m_times.back() + (1.0 / 80.0);

    m_forces.push_back(force);
    m_times.push_back(time);
    m_lastSampleArrival.restart();

    // Monotonic queues make extrema maintenance amortized O(1), rather than
    // scanning and shifting the entire visible trace on every sensor sample.
    while (!m_maxCandidates.empty() && m_maxCandidates.back().second <= force)
        m_maxCandidates.pop_back();
    m_maxCandidates.emplace_back(time, force);
    while (!m_minCandidates.empty() && m_minCandidates.back().second >= force)
        m_minCandidates.pop_back();
    m_minCandidates.emplace_back(time, force);

    const double cutoff = time - m_maxTimeWindow;
    while (!m_times.empty() && m_times.front() < cutoff) {
        m_forces.pop_front();
        m_times.pop_front();
    }
    while (!m_maxCandidates.empty() && m_maxCandidates.front().first < cutoff)
        m_maxCandidates.pop_front();
    while (!m_minCandidates.empty() && m_minCandidates.front().first < cutoff)
        m_minCandidates.pop_front();

    m_maxObservedForce = m_maxCandidates.empty()
        ? 0.0 : std::max(0.0, m_maxCandidates.front().second);
    m_minObservedForce = m_minCandidates.empty()
        ? 0.0 : std::min(0.0, m_minCandidates.front().second);
    const double observedMagnitude = std::max(
        std::abs(m_maxObservedForce), std::abs(m_minObservedForce));
    m_maxForce = std::max(5.0, observedMagnitude * 1.2);
    scheduleRepaint();
}

void ForcePlotWidget::clearData()
{
    m_repaintTimer.stop();
    m_lastSampleArrival.invalidate();
    m_forces.clear();
    m_times.clear();
    m_maxCandidates.clear();
    m_minCandidates.clear();
    m_maxObservedForce = 0.0;
    m_minObservedForce = 0.0;
    m_maxForce = 100.0;
    update();
}

void ForcePlotWidget::setTargetForce(double force)
{
    m_targetForce = force;
    update();
}

void ForcePlotWidget::setMaxTimeWindow(double seconds)
{
    if (std::isfinite(seconds) && seconds > 0.0) {
        m_maxTimeWindow = seconds;
        if (!m_times.empty()) {
            const double cutoff = m_times.back() - m_maxTimeWindow;
            while (!m_times.empty() && m_times.front() < cutoff) {
                m_forces.pop_front();
                m_times.pop_front();
            }
            while (!m_maxCandidates.empty() && m_maxCandidates.front().first < cutoff)
                m_maxCandidates.pop_front();
            while (!m_minCandidates.empty() && m_minCandidates.front().first < cutoff)
                m_minCandidates.pop_front();
            m_maxObservedForce = m_maxCandidates.empty()
                ? 0.0 : std::max(0.0, m_maxCandidates.front().second);
            m_minObservedForce = m_minCandidates.empty()
                ? 0.0 : std::min(0.0, m_minCandidates.front().second);
            m_maxForce = std::max(5.0, std::max(
                std::abs(m_maxObservedForce), std::abs(m_minObservedForce)) * 1.2);
        }
        update();
    }
}

void ForcePlotWidget::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);

    const int widgetWidth = width();
    const int widgetHeight = height();
    // Proportional margins leave more drawing area in compact desktop layouts.
    const int margin = qBound(28, qMin(widgetWidth, widgetHeight) / 14, 48);
    const int plotWidth = widgetWidth - 2 * margin;
    const int plotHeight = widgetHeight - 2 * margin;

    if (plotWidth <= 0 || plotHeight <= 0)
        return;

    painter.fillRect(rect(), QColor(255, 255, 255));
    painter.fillRect(margin, margin, plotWidth, plotHeight, QColor(250, 250, 255));
    painter.setFont(QFont("Arial", 7));
    painter.setPen(Qt::black);
    const QString axisTitle = m_unit == ForceUnit::Raw ? tr("Odczyt surowy [ADC]")
        : tr("Siła [%1]").arg(getUnitLabel());
    painter.drawText(QRect(margin, 0, plotWidth, margin), Qt::AlignLeft | Qt::AlignVCenter, axisTitle);
    painter.drawText(QRect(margin, margin + plotHeight, plotWidth, margin),
        Qt::AlignCenter, tr("Czas [s]"));
    if (m_forces.empty()) {
        painter.setPen(QColor(82, 100, 122));
        painter.drawText(QRect(margin, margin, plotWidth, plotHeight), Qt::AlignCenter, tr("Brak próbek"));
        return;
    }

    painter.setPen(QPen(QColor(200, 200, 200), 1, Qt::DashLine));
    for (int i = 1; i <= 4; ++i) {
        const int y = margin + (plotHeight * i / 5);
        painter.drawLine(margin, y, margin + plotWidth, y);
    }

    painter.setPen(QPen(Qt::black, 2));
    painter.drawLine(margin, margin + plotHeight, margin + plotWidth, margin + plotHeight);
    painter.drawLine(margin, margin, margin, margin + plotHeight);

    painter.setFont(QFont("Arial", 7));
    painter.setPen(Qt::black);
    const int tickGap = painter.fontMetrics().height() + 4;
    const int tickSteps = plotHeight >= 10 * tickGap ? 10 : (plotHeight >= 4 * tickGap ? 4 : 2);
    for (int i = 0; i <= tickSteps; ++i) {
        const int y = margin + plotHeight - (plotHeight * i / tickSteps);
        const double force = (-m_maxForce + (2.0 * m_maxForce * i / tickSteps)) *
            (m_unit == ForceUnit::Kilograms ? 1.0 / 9.80665 : 1.0);
        painter.drawText(5, y + 3,
            QString::number(force, 'f', m_unit == ForceUnit::Kilograms ? 2 : 0));
    }

    painter.setPen(QPen(QColor(150, 150, 150), 1, Qt::DashLine));
    const int zeroY = margin + plotHeight / 2;
    painter.drawLine(margin, zeroY, margin + plotWidth, zeroY);

    // A force target is meaningful only for calibrated force units, not raw ADC counts.
    if (m_unit != ForceUnit::Raw && m_targetForce > 0.0 && m_maxForce > 0.0) {
        const int targetY = margin + plotHeight - static_cast<int>(
            ((m_targetForce + m_maxForce) / (2.0 * m_maxForce)) * plotHeight);
        painter.setPen(QPen(QColor(255, 100, 100), 2, Qt::DashLine));
        painter.drawLine(margin, targetY, margin + plotWidth, targetY);
        painter.setPen(QColor(255, 100, 100));
        painter.drawText(margin + plotWidth - 60, targetY - 5,
                         QString("Cel [%1]").arg(getUnitLabel()));
    }

    if (m_forces.size() == 1) {
        const double y = margin + plotHeight -
            ((m_forces.front() + m_maxForce) / (2.0 * m_maxForce)) * plotHeight;
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(0, 100, 200));
        painter.drawEllipse(QPointF(margin + plotWidth / 2.0, y), 4.0, 4.0);
        return;
    }
    if (m_forces.size() < 2)
        return;

    // Shape-preserving cubic Hermite interpolation is evaluated on a 120 Hz
    // presentation grid. It never mutates the acquired sample buffer and is
    // therefore visual-only: repetition detection and records use real 80 SPS
    // samples exclusively.
    const std::size_t sampleCount = m_forces.size();
    const double minTime = m_times.front();
    const double maxTime = m_times.back();
    const double timeRange = maxTime > minTime ? maxTime - minTime : 1.0;
    constexpr double displayStepSeconds = 1.0 / 120.0;

    const auto secant = [this](std::size_t left, std::size_t right) {
        const double dt = m_times[right] - m_times[left];
        return dt > 0.0 ? (m_forces[right] - m_forces[left]) / dt : 0.0;
    };
    // Each segment can supply several display points. Its limited tangents
    // depend only on the current samples, not the position within the segment.
    std::size_t tangentSegment = sampleCount;
    double tangent0 = 0.0;
    double tangent1 = 0.0;
    const auto interpolate = [&](std::size_t segment, double time) {
        const double t0 = m_times[segment];
        const double t1 = m_times[segment + 1];
        const double y0 = m_forces[segment];
        const double y1 = m_forces[segment + 1];
        const double dt = t1 - t0;
        if (dt <= 0.0) return y1;

        if (segment != tangentSegment) {
            const double delta = (y1 - y0) / dt;
            tangent0 = segment > 0
                ? secant(segment - 1, segment + 1) : delta;
            tangent1 = segment + 2 < sampleCount
                ? secant(segment, segment + 2) : delta;

            // Fritsch-Carlson limiter prevents overshoot around sharp load changes.
            if (std::abs(delta) < 1e-12) {
                tangent0 = 0.0;
                tangent1 = 0.0;
            } else {
                if (tangent0 * delta <= 0.0) tangent0 = 0.0;
                if (tangent1 * delta <= 0.0) tangent1 = 0.0;
                const double alpha = tangent0 / delta;
                const double beta = tangent1 / delta;
                const double magnitude = alpha * alpha + beta * beta;
                if (magnitude > 9.0) {
                    const double scale = 3.0 / std::sqrt(magnitude);
                    tangent0 = scale * alpha * delta;
                    tangent1 = scale * beta * delta;
                }
            }
            tangentSegment = segment;
        }

        const double u = qBound(0.0, (time - t0) / dt, 1.0);
        const double u2 = u * u;
        const double u3 = u2 * u;
        const double value =
            (2.0 * u3 - 3.0 * u2 + 1.0) * y0 +
            (u3 - 2.0 * u2 + u) * dt * tangent0 +
            (-2.0 * u3 + 3.0 * u2) * y1 +
            (u3 - u2) * dt * tangent1;
        return qBound(qMin(y0, y1), value, qMax(y0, y1));
    };

    QPainterPath tracePath;
    if (sampleCount >= 2 && maxTime > minTime) {
        std::size_t segment = 0;
        bool started = false;
        const auto appendAt = [&](double time, double value, QPainterPath& path, bool& hasStarted) {
            const double x = margin + ((time - minTime) / timeRange) * plotWidth;
            const double y = margin + plotHeight -
                ((value + m_maxForce) / (2.0 * m_maxForce)) * plotHeight;
            const QPointF point(x, y);
            if (!hasStarted) {
                path.moveTo(point);
                hasStarted = true;
            } else {
                path.lineTo(point);
            }
        };

        for (double time = minTime; time < maxTime; time += displayStepSeconds) {
            while (segment + 1 < sampleCount - 1 && m_times[segment + 1] < time)
                ++segment;
            appendAt(time, interpolate(segment, time), tracePath, started);
        }
        appendAt(maxTime, m_forces.back(), tracePath, started);
    }

    if (sampleCount >= 2 && !tracePath.isEmpty()) {
        painter.setPen(QPen(QColor(0, 100, 200), 2.2, Qt::SolidLine,
                            Qt::RoundCap, Qt::RoundJoin));
        painter.setBrush(Qt::NoBrush);
        painter.drawPath(tracePath);

        // The trace has already been drawn; extend it in place for the fill.
        tracePath.lineTo(QPointF(margin + plotWidth, zeroY));
        tracePath.lineTo(QPointF(margin, zeroY));
        tracePath.closeSubpath();
        painter.setBrush(QBrush(QColor(0, 100, 200, 50)));
        painter.setPen(Qt::NoPen);
        painter.drawPath(tracePath);
    }

}

// ============================================================================
// MeasurementTab - Implementacja
// ============================================================================

MeasurementTab::MeasurementTab(QWidget *parent)
    : QWidget(parent)
    , m_mainLayout(nullptr)
    , m_visualLayout(nullptr)
    , m_controlLayout(nullptr)
    , m_btnStartStop(nullptr)
    , m_btnReadManual(nullptr)
    , m_btnReset(nullptr)
    , m_unitSelector(nullptr)
    , m_liveBox(nullptr)
    , m_forcePlot(nullptr)
    , m_lblCurrentForce(nullptr)
    , m_lblStatus(nullptr)
    , m_forceBar(nullptr)
    , m_lblSeriesInfo(nullptr)
    , m_seriesProgress(nullptr)
    , m_statsBox(nullptr)
    , m_statsTable(nullptr)
    , m_biomechBox(nullptr)
    , m_biomechTable(nullptr)
    , m_elasticConstantInput(nullptr)
    , m_patientMassInput(nullptr)
    , m_biomechSeriesSelector(nullptr)
    , m_rawBox(nullptr)
    , m_rawTable(nullptr)
    , m_isMeasuring(false)
    , m_currentSeries(1)
    , m_currentRepInSeries(0)
    , m_totalReps(0)
    , m_sampleRate(100.0)
    , m_targetForce(50.0)
    , m_sessionStartTime(0.0)
    , m_currentUnit(ForceUnit::Raw)
    , m_showRawValues(true)
    , m_inContraction(false)
    , m_repStartForce(0.0)
    , m_repPeakForce(0.0)
    , m_repStartTime(0.0)
    , m_repPeakTime(0.0)
    , m_trendsBox(nullptr)
    , m_trendsScrollArea(nullptr)
    , m_trendsContent(nullptr)
    , m_chkShowTrends(nullptr)
    , m_serialPort(nullptr)
{
    // Inicjalizacja połączenia szeregowego
    m_serialPort = std::make_shared<sensor::SerialCommunication>();
    m_measurementEngine = std::make_shared<biofeedback::measurement::MeasurementEngine>();
    m_trainingMeasurementEngine = std::make_shared<biofeedback::measurement::MeasurementEngine>();
    m_measurementAdapter = std::make_unique<sensor::MeasurementSerialAdapter>(
        *m_serialPort, m_measurementEngine, "desktop-hx711", "count");
    m_measurementCallbackToken = m_measurementEngine->subscribe(
        [this](const biofeedback::measurement::MeasurementSample& sample) {
            enqueueMeasurementSample(sample);
        });
    m_lastSensorData = sensor::SensorData();
    // RAW polarity affects presentation only. Signed calibration determines
    // physical force polarity; the acquisition journal preserves raw ADC.
    loadCalibrationProfile();
    m_repetitionDetector.setTargetForce(m_targetForce);
    
    // Device discovery and connection are owned by MainWindow's explicit device controls.
    // This widget never starts a detached background connection worker.
    // MeasurementTab nie posiada własnego terminala debugowego.
    // Wszystkie wiadomości debugowe są wysyłane do DebugManager,
    // który przekazuje je do centralnej zakładki DebugTab.
    
    setupUI();
    setupTrendsUI();
}

MeasurementTab::~MeasurementTab()
{
    // Reject new acquisitions and subscriber deliveries first. Then wait
    // for any in-flight durable commit before closing the journal worker.
    m_journalAdmission.store(false, std::memory_order_release);
    m_measurementSessionGeneration.fetch_add(1, std::memory_order_acq_rel);
    {
        std::lock_guard<std::mutex> lock(m_measurementQueueMutex);
        m_measurementQueueAccepting = false;
        m_measurementQueue.clear();
        m_measurementDrainScheduled = false;
        m_droppedMeasurementSamples = 0;
    }
    if (m_measurementEngine)
        m_measurementEngine->setCommitHook({});

    if (m_measurementEngine && m_measurementCallbackToken) {
        m_measurementEngine->unsubscribe(m_measurementCallbackToken);
        m_measurementCallbackToken = 0;
    }
    m_measurementAdapter.reset();
    closeSampleJournal();
    if (m_serialPort && m_dataCallbackToken) {
        m_serialPort->removeDataCallback(m_dataCallbackToken);
        m_dataCallbackToken = 0;
    }
}

void MeasurementTab::ensureCurrentSeriesInitialized()
{
    if (m_currentSeries < 1 || m_currentSeries > 3)
        return;

    if (!m_completedSeriesStats.isEmpty() &&
        m_completedSeriesStats.last().seriesNumber == m_currentSeries)
        return;

    SeriesStats currentSeries;
    currentSeries.seriesNumber = m_currentSeries;
    m_completedSeriesStats.append(currentSeries);
}


bool MeasurementTab::openSampleJournal()
{
    if (m_sampleJournalWriter.isAccepting()) return true;
    if (m_sampleJournalFailed) {
        // Preserve the failed segment for recovery and begin a fresh journal.
        m_sampleJournalPath.clear();
        m_activeSessionId.clear();
        m_journalNextSequence.store(
            static_cast<quint64>(m_recordedSamples.size()) + 1,
            std::memory_order_release);
        m_journalAdmission.store(false, std::memory_order_release);
        m_sampleJournalFailed = false;
    }
    if (m_sampleJournalPath.isEmpty()) {
        const QString dataDir = biofeedback::runtime::patientDirectory(m_patientId);
        if (!QDir().mkpath(dataDir)) return false;
        if (m_activeSessionId.isEmpty())
            m_activeSessionId = QUuid::createUuid().toString(QUuid::WithoutBraces);
        m_sampleJournalPath = QDir(dataDir).filePath(
            QStringLiteral("pomiar_%1.jsonl").arg(m_activeSessionId));
    }

    QByteArray headerLine;
    if (!QFile::exists(m_sampleJournalPath)) {
        QJsonObject header;
        header["recordType"] = "header";
        header["schemaVersion"] = 1;
        header["firstSequence"] = static_cast<qint64>(m_journalNextSequence.load(std::memory_order_acquire));
        header["sessionId"] = m_activeSessionId;
        header["patientId"] = m_patientId;
        header["date"] = QDateTime::currentDateTime().toString(Qt::ISODateWithMs);
        header["elasticConstantNPerM"] = m_elasticConstantInput
            ? m_elasticConstantInput->value() : 0.0;
        header["patientMassKg"] = m_patientMassInput
            ? m_patientMassInput->value() : 0.0;
        headerLine = QJsonDocument(header).toJson(QJsonDocument::Compact) + '\n';
    }

    QString error;
    if (!m_sampleJournalWriter.open(m_sampleJournalPath, headerLine, &error)) {
        m_sampleJournalFailed = true;
        if (m_lblStatus)
            m_lblStatus->setText(tr("Status: BŁĄD OTWARCIA DZIENNIKA — %1").arg(error));
        return false;
    }
    m_sampleJournalFailed = false;
    return true;
}

bool MeasurementTab::commitMeasurementSample(
    const biofeedback::measurement::MeasurementSample& sample)
{
    if (!m_journalAdmission.load(std::memory_order_acquire))
        return false;

    const quint64 sequence = m_journalNextSequence.load(std::memory_order_acquire);
    if (sequence == 0 ||
        sequence > static_cast<quint64>(std::numeric_limits<qint64>::max())) {
        m_sampleJournalFailed = true;
        m_journalAdmission.store(false, std::memory_order_release);
        QMetaObject::invokeMethod(this, [this] {
            if (m_isMeasuring && m_sampleJournalFailed) stopMeasurement();
        }, Qt::QueuedConnection);
        return false;
    }

    const double elapsed = m_sessionElapsedTimer.isValid()
        ? m_sessionElapsedOffsetSeconds + m_sessionElapsedTimer.elapsed() / 1000.0
        : m_sessionElapsedOffsetSeconds;
    bool calibratedMassAvailable = false;
    const double archivedValue = sample.isValid() && sample.unit == "count"
        ? static_cast<double>(sample.rawValue) : 0.0; // Preserve the signed hardware ADC value.
    const double calibratedMassKg = 0.0;
    QString quality = QString::fromLatin1(
        biofeedback::measurement::qualityName(sample.quality));
    if (sample.isValid() && sample.unit != "count")
        quality = QStringLiteral("invalid_unit");

    QJsonObject record;
    record["recordType"] = "sample";
    record["sequence"] = static_cast<qint64>(sequence);
    record["timestampUnixMs"] = static_cast<qint64>(sample.timestampUnixMs);
    record["deviceTimestampMs"] = static_cast<qint64>(sample.deviceTimestampMs);
    record["elapsedTimeSeconds"] = elapsed;
    record["value"] = archivedValue;
    record["rawValue"] = sample.rawValue;
    record["hasRawValue"] = true;
    record["calibratedMassKg"] = calibratedMassKg;
    record["hasCalibratedMass"] = calibratedMassAvailable;
    record["unit"] = "count";
    record["source"] = QString::fromStdString(sample.source);
    record["quality"] = quality;

    // Keep JSON serialization off the serial-ingest thread; the bounded writer
    // queue owns the implicitly-shared object and serializes it in its worker.
    if (!m_sampleJournalWriter.appendJson(record)) {
        m_sampleJournalFailed = true;
        m_journalAdmission.store(false, std::memory_order_release);
        QMetaObject::invokeMethod(this, [this] {
            if (m_isMeasuring && m_sampleJournalFailed) stopMeasurement();
        }, Qt::QueuedConnection);
        return false;
    }

    m_journalNextSequence.store(sequence + 1, std::memory_order_release);
    return true;
}

bool MeasurementTab::flushSampleJournal()
{
    const bool flushed = m_sampleJournalWriter.finish();
    if (!flushed)
        m_sampleJournalFailed = true;
    return flushed;
}

void MeasurementTab::closeSampleJournal()
{
    if (!m_sampleJournalWriter.finish())
        m_sampleJournalFailed = true;
}

bool MeasurementTab::restoreSampleJournalIntoSession()
{
    if (m_sampleJournalPath.isEmpty()) return false;

    QFile file(m_sampleJournalPath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) return false;

    QVector<RecordedMeasurementSample> journalSamples;
    bool headerSeen = false;
    quint64 expectedSequence = 1;
    quint64 firstSequence = 1;
    while (!file.atEnd()) {
        const QByteArray line = file.readLine();
        if (line.trimmed().isEmpty()) continue;

        QJsonParseError parseError;
        const QJsonDocument document = QJsonDocument::fromJson(line, &parseError);
        if (parseError.error != QJsonParseError::NoError || !document.isObject())
            return false;

        const QJsonObject object = document.object();
        const QString recordType = object.value("recordType").toString();
        if (!headerSeen) {
            if (recordType != "header" || object.value("schemaVersion").toInt() != 1)
                return false;
            if (object.value("patientId").toString() != m_patientId ||
                (!m_activeSessionId.isEmpty() &&
                 object.value("sessionId").toString() != m_activeSessionId))
                return false;
            firstSequence = object.value("firstSequence").toVariant().toULongLong();
            if (firstSequence == 0) return false;
            expectedSequence = firstSequence;
            headerSeen = true;
            continue;
        }

        if (recordType != "sample") return false;
        const quint64 sequence = object.value("sequence").toVariant().toULongLong();
        const double elapsed = object.value("elapsedTimeSeconds").toDouble(-1.0);
        const double value = object.value("value").toDouble(
            std::numeric_limits<double>::quiet_NaN());
        if (sequence != expectedSequence || !std::isfinite(elapsed) ||
            elapsed < 0.0 || !std::isfinite(value))
            return false;

        RecordedMeasurementSample sample;
        sample.sequence = sequence;
        sample.timestampUnixMs = object.value("timestampUnixMs").toVariant().toLongLong();
        sample.deviceTimestampMs = static_cast<quint32>(
            object.value("deviceTimestampMs").toVariant().toULongLong());
        sample.elapsedTimeSeconds = elapsed;
        sample.value = value;
        sample.rawValue = object.value("rawValue").toInt();
        sample.hasRawValue = object.value("hasRawValue").toBool();
        sample.calibratedMassKg = object.value("calibratedMassKg").toDouble();
        sample.hasCalibratedMass = object.value("hasCalibratedMass").toBool();
        sample.unit = object.value("unit").toString();
        sample.source = object.value("source").toString();
        sample.quality = object.value("quality").toString();
        journalSamples.append(sample);
        ++expectedSequence;
    }
    file.close();
    if (!headerSeen ||
        expectedSequence != m_journalNextSequence.load(std::memory_order_acquire))
        return false;

    const quint64 prefixCount = firstSequence - 1;
    if (prefixCount > static_cast<quint64>(m_recordedSamples.size()))
        return false;

    QVector<RecordedMeasurementSample> completeSamples =
        m_recordedSamples.mid(0, static_cast<int>(prefixCount));
    for (const auto& sample : journalSamples)
        completeSamples.append(sample);
    m_recordedSamples = std::move(completeSamples);

    m_rawForceBuffer.clear();
    m_timeBuffer.clear();
    if (m_forcePlot) m_forcePlot->clearData();
    for (const auto& sample : journalSamples) {
        if (sample.quality != "valid" || !std::isfinite(sample.value))
            continue;
        m_rawForceBuffer.append(sample.value);
        m_timeBuffer.append(sample.elapsedTimeSeconds);
        if (m_forcePlot)
            m_forcePlot->addSample(sample.value, sample.elapsedTimeSeconds);
    }
    constexpr int liveBufferCapacity = 10000;
    if (m_rawForceBuffer.size() > liveBufferCapacity)
        m_rawForceBuffer.remove(0, m_rawForceBuffer.size() - liveBufferCapacity);
    if (m_timeBuffer.size() > liveBufferCapacity)
        m_timeBuffer.remove(0, m_timeBuffer.size() - liveBufferCapacity);

    if (m_rawTable) m_rawTable->setRowCount(0);
    m_rawTableLastSequence = 0;
    if (m_rawBox)
        m_rawBox->setTitle(tr("Surowe dane (ostatnie 100 z %1 próbek)")
                               .arg(m_recordedSamples.size()));
    updateRawTableBatch(true);
    return true;
}

bool MeasurementTab::recoverSampleJournals(const QString& dataDir)
{
    QDir dir(dataDir);
    const QStringList journals = dir.entryList(
        QStringList() << "pomiar_*.jsonl", QDir::Files, QDir::Name);
    bool recoveredAny = false;
    QSet<QString> loadedIds;
    loadedIds.reserve(m_patientSessions.size() + journals.size());
    for (const auto& existing : std::as_const(m_patientSessions))
        loadedIds.insert(existing.sessionId);

    for (const QString& fileName : journals) {
        const QString path = dir.filePath(fileName);
        if (path == m_sampleJournalPath) continue;
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) continue;

        MeasurementSession session;
        bool validHeader = false;
        bool malformed = false;
        quint64 expectedSequence = 1;
        while (!file.atEnd()) {
            QByteArray line = file.readLine();
            if (line.trimmed().isEmpty()) continue;
            QJsonParseError parseError;
            const QJsonDocument doc = QJsonDocument::fromJson(line, &parseError);
            if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
                // A power loss can leave only the final append incomplete.
                // Keep the preceding fully flushed records and ignore that tail.
                if (file.atEnd()) break;
                malformed = true;
                break;
            }
            const QJsonObject object = doc.object();
            const QString recordType = object["recordType"].toString();
            if (!validHeader) {
                if (recordType != "header" || object["schemaVersion"].toInt() != 1)
                    { malformed = true; break; }
                session.sessionId = object["sessionId"].toString();
                session.patientId = object["patientId"].toString();
                session.date = object["date"].toString();
                session.elasticConstantNPerM = object["elasticConstantNPerM"].toDouble();
                session.patientMassKg = object["patientMassKg"].toDouble();
                if (session.sessionId.isEmpty() || session.patientId != m_patientId)
                    { malformed = true; break; }
                // A loaded session already takes precedence over this journal.
                // Stop before decoding its samples; leave the journal on disk.
                if (loadedIds.contains(session.sessionId)) break;
                expectedSequence = object["firstSequence"].toVariant().toULongLong();
                if (expectedSequence == 0) expectedSequence = 1;
                validHeader = true;
                continue;
            }
            if (recordType != "sample") { malformed = true; break; }
            const quint64 sequence = object["sequence"].toVariant().toULongLong();
            const double elapsed = object["elapsedTimeSeconds"].toDouble(-1.0);
            const double value = object["value"].toDouble(
                std::numeric_limits<double>::quiet_NaN());
            if (sequence != expectedSequence || !std::isfinite(elapsed) ||
                elapsed < 0.0 || !std::isfinite(value)) {
                malformed = true;
                break;
            }
            RecordedMeasurementSample sample;
            sample.sequence = sequence;
            sample.timestampUnixMs = object["timestampUnixMs"].toVariant().toLongLong();
            sample.deviceTimestampMs = static_cast<quint32>(
                object["deviceTimestampMs"].toVariant().toULongLong());
            sample.elapsedTimeSeconds = elapsed;
            sample.value = value;
            sample.rawValue = object["rawValue"].toInt();
            sample.hasRawValue = object["hasRawValue"].toBool();
            sample.calibratedMassKg = object["calibratedMassKg"].toDouble();
            sample.hasCalibratedMass = object["hasCalibratedMass"].toBool();
            sample.unit = object["unit"].toString();
            sample.source = object["source"].toString();
            sample.quality = object["quality"].toString();
            session.samples.append(sample);
            ++expectedSequence;
        }
        file.close();

        if (!validHeader || malformed || session.samples.isEmpty()) continue;
        // Materialize the recovered stream as a normal, selectable JSON
        // session so it remains accessible after this in-memory recovery.
        const QString recoveredPath = dir.filePath(
            QStringLiteral("pomiar_odzyskany_%1_%2.json")
                .arg(QDateTime::currentMSecsSinceEpoch())
                .arg(QUuid::createUuid().toString(QUuid::WithoutBraces)));
        const QByteArray recoveredPayload = serializeSessionToJSON(session);
        QSaveFile recoveredFile(recoveredPath);
        if (recoveredFile.open(QIODevice::WriteOnly) &&
            recoveredFile.write(recoveredPayload) == recoveredPayload.size() &&
            recoveredFile.commit()) {
            QFile::setPermissions(recoveredPath,
                QFileDevice::ReadOwner | QFileDevice::WriteOwner);
        }
        loadedIds.insert(session.sessionId);
        m_patientSessions.append(std::move(session));
        recoveredAny = true;
    }
    return recoveredAny;
}

void MeasurementTab::ensureSessionClockStarted()
{
    std::cout << "[DEBUG] ensureSessionClockStarted: m_sessionStartTime=" << m_sessionStartTime << std::endl;
    
    if (m_sessionStartTime <= 0.0) {
        m_sessionStartTime = QDateTime::currentMSecsSinceEpoch() / 1000.0;
        m_sessionElapsedTimer.start();
    } else if (!m_sessionElapsedTimer.isValid()) {
        m_sessionElapsedTimer.start();
    }
}

void MeasurementTab::setupUI()
{
    m_mainLayout = new QVBoxLayout(this);
    m_mainLayout->setSpacing(4);
    m_mainLayout->setContentsMargins(6, 6, 6, 6);

    // Main workspace: measurement and analysis use 89% of the width;
    // configuration and file actions remain in a compact right-hand column.
    auto* workspaceSplitter = new ProportionalWorkspaceSplitter(this);
    workspaceSplitter->setChildrenCollapsible(false);
    workspaceSplitter->setHandleWidth(5);

    auto* visualScroll = new QScrollArea(workspaceSplitter);
    visualScroll->setWidgetResizable(true);
    visualScroll->setFrameShape(QFrame::NoFrame);
    auto* visualPanel = new QWidget(visualScroll);
    m_visualLayout = new QVBoxLayout(visualPanel);
    m_visualLayout->setSpacing(8);
    m_visualLayout->setContentsMargins(4, 4, 4, 4);

    auto* optionsScroll = new QScrollArea(workspaceSplitter);
    optionsScroll->setWidgetResizable(true);
    optionsScroll->setFrameShape(QFrame::NoFrame);
    optionsScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* optionsPanel = new QWidget(optionsScroll);
    auto* optionsLayout = new QVBoxLayout(optionsPanel);
    optionsLayout->setSpacing(4);
    optionsLayout->setContentsMargins(3, 3, 3, 3);
    auto* optionsHeading = new QLabel(tr("STEROWANIE I OPCJE"), optionsPanel);
    optionsHeading->setStyleSheet("font-weight:700;color:#40516a;");
    optionsLayout->addWidget(optionsHeading);

    visualScroll->setWidget(visualPanel);
    optionsScroll->setWidget(optionsPanel);
    workspaceSplitter->addWidget(visualScroll);
    workspaceSplitter->addWidget(optionsScroll);
    // ProportionalWorkspaceSplitter reapplies the 89:11 layout on every resize.
    // The right-hand options sidebar is capped at 11% of the workspace.
    // It remains user-resizable toward a narrower width on large displays.
    connect(workspaceSplitter, &QSplitter::splitterMoved, workspaceSplitter,
            [workspaceSplitter](int position, int) {
        const int availableWidth = workspaceSplitter->width() - workspaceSplitter->handleWidth();
        const int maxVisualWidth = availableWidth * 89 / 100;
        if (position < maxVisualWidth) {
            workspaceSplitter->setSizes({maxVisualWidth, availableWidth - maxVisualWidth});
        }
    });
    m_mainLayout->addWidget(workspaceSplitter, 1);

    // Sekcja kontrolna w prawej, wąskiej kolumnie.
    m_controlLayout = new QVBoxLayout();
    m_controlLayout->setSpacing(3);
    m_controlLayout->setContentsMargins(2, 2, 2, 2);
    
    m_btnStartStop = new QPushButton("START", this);
    m_btnStartStop->setMinimumHeight(34);
    const auto recordingDescription = tr("Rozpocznij lub zatrzymaj rejestrację pomiaru");
    m_btnStartStop->setToolTip(recordingDescription);
    m_btnStartStop->setAccessibleDescription(recordingDescription);
    m_btnStartStop->setFont(QFont("Arial", 7, QFont::Bold));
    gui::navigation::configureButton(*m_btnStartStop, gui::navigation::ButtonRole::Primary,
        QStringLiteral("media-playback-start"), QStyle::SP_MediaPlay);
    connect(m_btnStartStop, &QPushButton::clicked, this, &MeasurementTab::onToggleMeasurement);
    
    m_btnReadManual = new QPushButton("ODCZYT", this);
    gui::navigation::configureButton(*m_btnReadManual, gui::navigation::ButtonRole::Secondary,
        QStringLiteral("view-refresh"), QStyle::SP_BrowserReload);
    m_btnReadManual->setMinimumHeight(30);
    const auto singleReadDescription = tr("Wczytaj jedną nową próbkę z czujnika poza aktywną rejestracją.");
    m_btnReadManual->setToolTip(singleReadDescription);
    m_btnReadManual->setAccessibleDescription(singleReadDescription);
    m_btnReadManual->setFont(QFont("Arial", 7));
    connect(m_btnReadManual, &QPushButton::clicked, this, &MeasurementTab::onReadSingleSample);
    
    // One visible control per intent; the formats remain separate actions.
    m_btnFileSave = new QToolButton(this);
    m_btnFileSave->setObjectName(QStringLiteral("measurementSaveMenu"));
    gui::navigation::configureButton(*m_btnFileSave, gui::navigation::ButtonRole::Secondary,
        QStringLiteral("document-save"), QStyle::SP_DialogSaveButton);
    m_btnFileSave->setText(tr("Zapisz…"));
    m_btnFileSave->setAccessibleName(tr("Zapisz lub eksportuj pomiary"));
    m_btnFileSave->setMinimumHeight(30);
    m_btnFileSave->setToolTip(tr("Eksport statystyk lub zapis sesji w kartotece"));
    m_btnFileSave->setPopupMode(QToolButton::InstantPopup);
    auto* saveMenu = new QMenu(m_btnFileSave);
    saveMenu->setAccessibleName(tr("Zapis i eksport pomiarów"));
    auto* csvExport = saveMenu->addAction(tr("Eksport statystyk do CSV…"));
    csvExport->setObjectName(QStringLiteral("measurementExportCsv"));
    csvExport->setShortcut(QKeySequence::Save);
    csvExport->setShortcutContext(Qt::WidgetWithChildrenShortcut);
    addAction(csvExport);
    connect(csvExport, &QAction::triggered, this, &MeasurementTab::onSaveData);
    auto* jsonSave = saveMenu->addAction(tr("Zapisz sesję w kartotece (JSON)"));
    connect(jsonSave, &QAction::triggered, this, &MeasurementTab::onSaveMeasurementJSON);
    m_btnFileSave->setMenu(saveMenu);

    m_btnFileLoad = new QToolButton(this);
    m_btnFileLoad->setObjectName(QStringLiteral("measurementLoadMenu"));
    gui::navigation::configureButton(*m_btnFileLoad, gui::navigation::ButtonRole::Secondary,
        QStringLiteral("document-open"), QStyle::SP_DialogOpenButton);
    m_btnFileLoad->setText(tr("Wczytaj…"));
    m_btnFileLoad->setAccessibleName(tr("Wczytaj plik pomiarów"));
    m_btnFileLoad->setMinimumHeight(30);
    m_btnFileLoad->setToolTip(tr("Wczytaj statystyki CSV lub sesję JSON"));
    m_btnFileLoad->setPopupMode(QToolButton::InstantPopup);
    auto* loadMenu = new QMenu(m_btnFileLoad);
    loadMenu->setAccessibleName(tr("Wczytywanie pomiarów"));
    auto* csvLoad = loadMenu->addAction(tr("Wczytaj statystyki CSV…"));
    connect(csvLoad, &QAction::triggered, this, &MeasurementTab::onLoadData);
    auto* jsonLoad = loadMenu->addAction(tr("Wczytaj sesję JSON…"));
    connect(jsonLoad, &QAction::triggered, this, &MeasurementTab::onLoadMeasurementJSON);
    m_btnFileLoad->setMenu(loadMenu);

    m_btnReset = new QPushButton("RESET SESJI", this);
    m_btnReset->setObjectName(QStringLiteral("measurementResetSession"));
    gui::navigation::configureButton(*m_btnReset, gui::navigation::ButtonRole::Destructive,
        QStringLiteral("edit-clear"), QStyle::SP_DialogResetButton);
    m_btnReset->setMinimumHeight(30);
    const auto resetScope = tr("Wyczyść bieżącą sesję pomiarową. Zapisane pliki sesji pozostają na dysku.");
    m_btnReset->setToolTip(resetScope);
    m_btnReset->setAccessibleDescription(resetScope);
    m_btnReset->setFont(QFont("Arial", 7));
    connect(m_btnReset, &QPushButton::clicked, this, &MeasurementTab::requestResetSession);
    
    // Wybór jednostki siły
    m_unitSelector = new QComboBox(this);
    m_unitSelector->setObjectName(QStringLiteral("measurementUnit"));
    m_unitSelector->addItem(tr("RAW (ADC)"), static_cast<int>(ForceUnit::Raw));
    m_unitSelector->addItem(tr("Siła (N)"), static_cast<int>(ForceUnit::Newtons));
    m_unitSelector->addItem(tr("Siła (kgf)"), static_cast<int>(ForceUnit::Kilograms));
    m_unitSelector->setCurrentIndex(0);  // Domyślnie RAW; bez kalibracji
    m_unitSelector->setMinimumHeight(30);
    m_unitSelector->setToolTip(tr("Wybierz jednostkę przed rozpoczęciem nowej sesji. N i kgf wymagają kalibracji."));
    m_unitSelector->setAccessibleDescription(m_unitSelector->toolTip());
    m_unitSelector->setFont(QFont("Arial", 7));
    connect(m_unitSelector, QOverload<int>::of(&QComboBox::currentIndexChanged), 
            this, [this](int index) {
        if (index < 0) return;
        int unitValue = m_unitSelector->itemData(index).toInt();
        setCurrentUnit(static_cast<ForceUnit>(unitValue));
    });
    
    m_chkShowTrends = new QCheckBox(tr("Pokaż trendy"), this);
    m_chkShowTrends->setFont(QFont("Arial", 7, QFont::Bold));
    m_chkShowTrends->setObjectName(QStringLiteral("measurementTrends"));
    m_chkShowTrends->setMinimumHeight(30);
    m_chkShowTrends->setToolTip(tr("Pokaż lub ukryj trendy zapisanych sesji. Ukrycie widoku nie usuwa sesji."));
    m_chkShowTrends->setAccessibleDescription(m_chkShowTrends->toolTip());
    connect(m_chkShowTrends, &QCheckBox::toggled, this, &MeasurementTab::onShowTrends);
    
    m_controlLayout->addWidget(m_btnStartStop);
    m_controlLayout->addWidget(m_btnReadManual);
    m_controlLayout->addWidget(m_btnFileSave);
    m_controlLayout->addWidget(m_btnFileLoad);
    m_controlLayout->addWidget(m_btnReset);
    optionsLayout->addLayout(m_controlLayout);

    auto* viewSettings = new QGroupBox(tr("Ustawienia karty"), optionsPanel);
    auto* viewLayout = new QVBoxLayout(viewSettings);
    viewLayout->setContentsMargins(4, 8, 4, 4);
    auto* unitLabel = new QLabel(tr("&Jednostka:"), viewSettings);
    unitLabel->setBuddy(m_unitSelector);
    viewLayout->addWidget(unitLabel);
    viewLayout->addWidget(m_unitSelector);
    viewLayout->addWidget(m_chkShowTrends);

    m_calibrationStatusLabel = new QLabel(viewSettings);
    m_calibrationStatusLabel->setObjectName(QStringLiteral("measurementCalibrationStatus"));
    m_calibrationStatusLabel->setTextFormat(Qt::PlainText);
    m_calibrationStatusLabel->setWordWrap(true);
    viewLayout->addWidget(m_calibrationStatusLabel);
    auto* calibrationDetails = new QPushButton(tr("Szczegóły profilu…"), viewSettings);
    calibrationDetails->setObjectName(QStringLiteral("measurementCalibrationDetails"));
    calibrationDetails->setToolTip(tr("Pokaż wynik ostatniego wczytania profilu bez jego przeładowywania"));
    calibrationDetails->setAccessibleDescription(calibrationDetails->toolTip());
    connect(calibrationDetails, &QPushButton::clicked, this, &MeasurementTab::showCalibrationDetails);
    viewLayout->addWidget(calibrationDetails);
    updateCalibrationStatus();
    optionsLayout->addWidget(viewSettings);
    
    // Panel żywy z wykresem
    m_liveBox = new QGroupBox("Podgląd Na Żywo", this);
    m_liveBox->setFont(QFont("Arial", 7, QFont::Bold));
    QVBoxLayout* liveLayout = new QVBoxLayout();
    liveLayout->setSpacing(10);
    
    m_forcePlot = new ForcePlotWidget(this);
    m_forcePlot->setTargetForce(m_targetForce);
    m_forcePlot->setMaxTimeWindow(10.0);
    m_forcePlot->setMinimumHeight(360);
    m_forcePlot->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    
    m_lblCurrentForce = new QLabel(tr("Aktualny odczyt: —"), this);
    m_lblCurrentForce->setFont(QFont("Arial", 8, QFont::Bold));
    m_lblCurrentForce->setAlignment(Qt::AlignCenter);
    m_lblCurrentForce->setMinimumHeight(30);
    
    m_forceBar = new QProgressBar(this);
    m_forceBar->setRange(-100, 100);  // Zakres od -100 do +100 dla wartości ujemnych i dodatnich
    m_forceBar->setValue(0);
    m_forceBar->setFormat(QStringLiteral("—"));
    m_forceBar->setMinimumHeight(25);
    
    m_lblStatus = new QLabel("Status: GOTOWY", this);
    m_lblStatus->setFont(QFont("Arial", 7, QFont::Bold));
    m_lblStatus->setStyleSheet("color: blue; font-weight: bold;");
    m_lblStatus->setMinimumHeight(25);
    
    m_lblSeriesInfo = new QLabel("Seria: 0/3 | Powtórzenia: 0/8", this);
    m_lblSeriesInfo->setFont(QFont("Arial", 7));
    m_lblSeriesInfo->setMinimumHeight(25);
    
    m_seriesProgress = new QProgressBar(this);
    m_seriesProgress->setRange(0, 24);  // 3 serie x 8 powtórzeń
    m_seriesProgress->setValue(0);
    m_seriesProgress->setFormat("Postęp: %v/24");
    m_seriesProgress->setMinimumHeight(25);
    
    liveLayout->addWidget(m_forcePlot);
    liveLayout->addWidget(m_lblCurrentForce);
    liveLayout->addWidget(m_forceBar);
    liveLayout->addWidget(m_lblStatus);
    liveLayout->addWidget(m_lblSeriesInfo);
    liveLayout->addWidget(m_seriesProgress);
    
    m_liveBox->setLayout(liveLayout);
    m_visualLayout->addWidget(m_liveBox, 3);
    

    // MeasurementTab nie posiada własnego terminala debugowego.
    // Wszystkie wiadomości debugowe są wysyłane do centralnej zakładki DebugTab
    // poprzez DebugManager.
    
    // Tabela statystyk
    m_statsBox = new QGroupBox("Statystyki Serii i Powtórzeń", this);
    m_statsBox->setFont(QFont("Arial", 8, QFont::Bold));
    QVBoxLayout* statsLayout = new QVBoxLayout();
    
    m_statsTable = new QTableWidget(this);
    m_statsTable->setColumnCount(12);
    m_statsTable->setHorizontalHeaderLabels({
        "Seria", "Powt.", "Szczyt [N]", "Czas do szczytu [s]", 
        "Rise Rate [N/s]", "Fall Rate [N/s]", "Top 8% [s]", "Bottom 8% [s]",
        "Impuls [N·s]", "Średnia [N]", "Mediana [N]", "Dominanta [N]"
    });
    m_statsTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_statsTable->setAlternatingRowColors(true);
    m_statsTable->setFont(QFont("Arial", 7));
    m_statsTable->setMinimumHeight(200);
    
    statsLayout->addWidget(m_statsTable);
    m_statsBox->setLayout(statsLayout);
    m_visualLayout->addWidget(m_statsBox);

    // Pełna tabela 65 wskaźników; status oddziela wynik liczbowy od braku danych.
    m_biomechBox = new QGroupBox("Parametry biomechaniczne (65)", this);
    m_biomechBox->setFont(QFont("Arial", 8, QFont::Bold));
    QVBoxLayout* biomechLayout = new QVBoxLayout();
    QHBoxLayout* calibrationLayout = new QHBoxLayout();
    calibrationLayout->addWidget(new QLabel(tr("Sztywność układu [N/m]:"), this));
    m_elasticConstantInput = new QDoubleSpinBox(this);
    m_elasticConstantInput->setRange(0.0, 1000000.0);
    m_elasticConstantInput->setDecimals(2);
    m_elasticConstantInput->setSingleStep(10.0);
    m_elasticConstantInput->setSpecialValueText(tr("Brak kalibracji"));
    m_elasticConstantInput->setValue(0.0);
    m_elasticConstantInput->setToolTip(
        tr("Wprowadź zmierzoną sztywność układu sprężystego. Nie wpisuj wartości szacunkowej."));
    calibrationLayout->addWidget(m_elasticConstantInput);
    calibrationLayout->addWidget(new QLabel(tr("Masa pacjenta [kg]:"), this));
    m_patientMassInput = new QDoubleSpinBox(this);
    m_patientMassInput->setRange(0.0, 500.0);
    m_patientMassInput->setDecimals(2);
    m_patientMassInput->setSingleStep(0.5);
    m_patientMassInput->setSpecialValueText(tr("Brak danych"));
    m_patientMassInput->setValue(0.0);
    calibrationLayout->addWidget(m_patientMassInput);
    auto* seriesLabel = new QLabel(tr("Wyniki serii:"), this);
    m_biomechSeriesSelector = new QComboBox(this);
    seriesLabel->setBuddy(m_biomechSeriesSelector);
    m_biomechSeriesSelector->setAccessibleName(tr("Wyniki serii"));
    const auto seriesViewHelp = tr("Wybiera wyniki całej sesji lub jednej serii w tej tabeli. "
                                   "Nie zmienia pomiaru ani zapisanych danych.");
    m_biomechSeriesSelector->setToolTip(seriesViewHelp);
    m_biomechSeriesSelector->setAccessibleDescription(seriesViewHelp);
    calibrationLayout->addWidget(seriesLabel);
    m_biomechSeriesSelector->setMinimumWidth(110);
    calibrationLayout->addWidget(m_biomechSeriesSelector);
    biomechLayout->addLayout(calibrationLayout);
    connect(m_biomechSeriesSelector, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, [this](int) { updateBiomechanicalTable(); });
    connect(m_elasticConstantInput, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
            this, [this](double) { recalculateBiomechanicalResults(); });
    connect(m_patientMassInput, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
            this, [this](double) { recalculateBiomechanicalResults(); });

    m_biomechTable = new QTableWidget(this);
    m_biomechTable->setColumnCount(4);
    m_biomechTable->setHorizontalHeaderLabels(
        {"Parametr", "Wartość", "Jednostka", "Dostępność"});
    m_biomechTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_biomechTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_biomechTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_biomechTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    m_biomechTable->setRowCount(static_cast<int>(BiomechanicalParams::ParameterCount));
    m_biomechTable->setAlternatingRowColors(true);
    m_biomechTable->setMaximumHeight(480);
    m_biomechTable->setFont(QFont("Arial", 7));
    biomechLayout->addWidget(m_biomechTable);
    m_biomechBox->setLayout(biomechLayout);
    m_visualLayout->addWidget(m_biomechBox);
    updateBiomechanicalTable();

    // Tabela surowych danych
    m_rawBox = new QGroupBox("Surowe Dane (ostatnie 100 próbek)", this);
    m_rawBox->setFont(QFont("Arial", 8, QFont::Bold));
    QVBoxLayout* rawLayout = new QVBoxLayout();
    
    m_rawTable = new QTableWidget(this);
    m_rawTable->setColumnCount(2);
    m_rawTable->setHorizontalHeaderLabels({"Czas [s]", "Siła [N]"});
    m_rawTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_rawTable->setMaximumHeight(150);
    m_rawTable->setFont(QFont("Arial", 7));
    
    rawLayout->addWidget(m_rawTable);
    m_rawBox->setLayout(rawLayout);
    m_visualLayout->addWidget(m_rawBox);
    optionsLayout->addStretch(1);
}

void MeasurementTab::setupTrendsUI()
{
    m_trendsBox = new QGroupBox("Trendy Długoterminowe", this);
    m_trendsBox->setVisible(false);
    
    QVBoxLayout* trendsLayout = new QVBoxLayout();
    
    m_trendsScrollArea = new QScrollArea(this);
    m_trendsScrollArea->setWidgetResizable(true);
    m_trendsScrollArea->setMinimumHeight(300);
    
    m_trendsContent = new QWidget();
    QVBoxLayout* contentLayout = new QVBoxLayout(m_trendsContent);
    
    QLabel* lblInfo = new QLabel("Wykresy trendów długoterminowych dla pacjenta: " + m_patientId, this);
    lblInfo->setFont(QFont("Arial", 8, QFont::Bold));
    contentLayout->addWidget(lblInfo);
    
    m_trendsScrollArea->setWidget(m_trendsContent);
    trendsLayout->addWidget(m_trendsScrollArea);
    
    m_trendsBox->setLayout(trendsLayout);
    m_visualLayout->addWidget(m_trendsBox);
    m_visualLayout->addStretch(1);
}

void MeasurementTab::setPatientId(const QString& id)
{
    if (m_patientId == id) return;

    // Never carry samples or a live journal across patient boundaries.
    // resetSession() closes and flushes the old patient's journal before
    // clearing the in-memory stream, so an interrupted session remains
    // recoverable only in the directory belonging to its original patient.
    const bool hasActivePatientData =
        !m_recordedSamples.isEmpty() || !m_completedSeriesStats.isEmpty() ||
        m_sampleJournalWriter.isAccepting() || !m_sampleJournalPath.isEmpty();
    if (hasActivePatientData)
        resetSession();

    // A cached frame or queued GUI callback from the previous patient is
    // not eligible for preview, calibrated publication or manual capture.
    m_patientSensorAdmissionNs = monotonicNowNs();
    m_lastSensorData = sensor::SensorData();
    m_lastSensorArrivalNs = 0;
    m_lastManualCaptureArrivalNs = 0;
    m_hasPreviewTimestampOrigin = false;
    if (m_forcePlot) m_forcePlot->clearData();
    if (m_lblCurrentForce) m_lblCurrentForce->setText(tr("Aktualny odczyt: —"));
    if (m_forceBar) {
        m_forceBar->setValue(0);
        m_forceBar->setFormat(QStringLiteral("—"));
    }

    if (m_patientMassInput) {
        const QSignalBlocker blocker(m_patientMassInput);
        m_patientMassInput->setValue(0.0);
    }
    m_patientId = id;
    m_patientSessions.clear();
    updateTrendsView();
}

void MeasurementTab::onPatientChanged(const QString& pesel, const QString& /*patientDataPath*/)
{
    // Zmiana pacjenta unieważnia masę przypisaną do poprzedniej osoby.
    setPatientId(pesel);
    
    if (!pesel.isEmpty()) loadPatientTrends();
}

void MeasurementTab::loadAllHistoricalMeasurements()
{
    if (m_patientId.isEmpty()) {
        return;
    }
    
    QString dataDir = biofeedback::runtime::patientDirectory(m_patientId);
    QDir dir(dataDir);
    if (!dir.exists()) {
        return;
    }
    
    // Wczytaj wszystkie historyczne sesje JSON
    const QStringList jsonFiles = dir.entryList(QStringList() << "pomiar_*.json", QDir::Files);
    QSet<QString> seen;
    seen.reserve(m_patientSessions.size() + jsonFiles.size());
    for (const auto& existing : std::as_const(m_patientSessions))
        if (existing.patientId == m_patientId) seen.insert(existing.sessionId);

    for (const QString& fileName : jsonFiles) {
        QString filePath = dataDir + "/" + fileName;
        QFile file(filePath);
        if (file.open(QIODevice::ReadOnly)) {
            QByteArray jsonContent;
            if (!measurementjson::readArchiveJson(file, jsonContent)) continue;
            file.close();

            MeasurementSession session = deserializeSessionFromJSON(jsonContent, false);
            if (measurementjson::admitHistorySession(session.sessionId, session.patientId,
                                                     m_patientId, seen)) {
                m_patientSessions.append(std::move(session));
            }
        }
    }
    // Prefer a finalized JSON session over its still-present journal.
    // The admission pass above must precede recovery of unfinished sessions.
    recoverSampleJournals(dataDir);
}

void MeasurementTab::setTargetForce(double force)
{
    m_targetForce = force;
    m_repetitionDetector.setTargetForce(force);
    m_forcePlot->setTargetForce(force);
}

bool MeasurementTab::isMeasurementActive() const
{
    return m_isMeasuring;
}

void MeasurementTab::startMeasurement()
{
    std::cout << "[DEBUG] startMeasurement START: m_isMeasuring=" << m_isMeasuring << std::endl;
    
    if (m_isMeasuring) {
        std::cout << "[DEBUG] startMeasurement END: already measuring" << std::endl;
        return;
    }
    if (!m_serialPort || !m_serialPort->isConnected()) {
        QMessageBox::warning(this, tr("Brak urządzenia"),
                             tr("Połącz czujnik HX711 przed rozpoczęciem pomiaru."));
        return;
    }
    if (!openSampleJournal()) {
        QMessageBox::critical(this, tr("Błąd dziennika pomiaru"),
                              tr("Nie można utworzyć trwałego dziennika próbek. Pomiar nie został rozpoczęty."));
        return;
    }
    // Install the durable boundary only for an active measurement session.
    // TrainingTab can consume the shared engine normally while this tab is idle.
    if (m_measurementEngine) {
        m_measurementEngine->setCommitHook(
            [this](const biofeedback::measurement::MeasurementSample& sample) {
                return commitMeasurementSample(sample);
            });
    }

    std::cout << "[DEBUG] startMeasurement: Calling ensureCurrentSeriesInitialized" << std::endl;
    {
        std::lock_guard<std::mutex> lock(m_measurementQueueMutex);
        m_measurementQueue.clear();
        m_measurementDrainScheduled = false;
        m_droppedMeasurementSamples = 0;
        m_totalDroppedMeasurementSamples = 0;
        m_uiDispatchLatencyWindowMs.clear();
        m_lastDispatchLatencyReportMs = 0;
    }
    ensureCurrentSeriesInitialized();
    m_inContraction = false;
    m_hasDeviceTimestampOrigin = false;
    m_deviceTimestampOriginMs = 0;
    m_repetitionDetector.reset();
    m_currentRepForces.clear();
    m_currentRepTimes.clear();
    m_isMeasuring = true;
    std::cout << "[DEBUG] startMeasurement: Calling ensureSessionClockStarted" << std::endl;
    ensureSessionClockStarted();
    m_lastLiveUiRefreshMs = -16;
    m_measurementSessionGeneration.fetch_add(1, std::memory_order_acq_rel);
    m_journalAdmission.store(true, std::memory_order_release);
    
    updateUnitSelection();
    m_btnReadManual->setEnabled(false);
    m_btnFileSave->setEnabled(false);
    m_btnFileLoad->setEnabled(false);
    m_btnReset->setEnabled(false);
    m_btnStartStop->setText("STOP");
    gui::navigation::configureButton(*m_btnStartStop, gui::navigation::ButtonRole::Stop,
        QStringLiteral("media-playback-stop"), QStyle::SP_MediaStop);
    m_lblStatus->setText("Status: REJESTRACJA...");
    m_lblStatus->setStyleSheet("color: red; font-weight: bold;");
    
    std::cout << "[DEBUG] startMeasurement: emit measurementStarted" << std::endl;
    emit measurementStarted();
    
    std::cout << "[DEBUG] startMeasurement END" << std::endl;
}

void MeasurementTab::stopMeasurement()
{
    std::cout << "[DEBUG] stopMeasurement START: m_isMeasuring=" << m_isMeasuring 
              << " m_inContraction=" << m_inContraction 
              << " m_currentRepForces.size()=" << m_currentRepForces.size() << std::endl;
    
    if (!m_isMeasuring) {
        std::cout << "[DEBUG] stopMeasurement END: not measuring" << std::endl;
        return;
    }
    
    m_journalAdmission.store(false, std::memory_order_release);
    m_measurementSessionGeneration.fetch_add(1, std::memory_order_acq_rel);
    {
        std::lock_guard<std::mutex> lock(m_measurementQueueMutex);
        // Anything still queued at STOP is a presentation/analysis drop;
        // the durable journal already contains those samples.
        m_totalDroppedMeasurementSamples += m_measurementQueue.size();
        m_measurementQueue.clear();
        m_measurementDrainScheduled = false;
        m_droppedMeasurementSamples = 0;
    }
    // setCommitHook takes the engine mutex, forming a barrier behind any
    // in-flight commit before the writer is drained and closed.
    if (m_measurementEngine)
        m_measurementEngine->setCommitHook({});
    m_isMeasuring = false;
    const bool journalFlushed = flushSampleJournal();
    closeSampleJournal();
    const bool journalRestored = journalFlushed && !m_sampleJournalFailed &&
                                 restoreSampleJournalIntoSession();
    if (journalFlushed && !journalRestored)
        m_sampleJournalFailed = true;
    updateRawTableBatch(true);
    
    // An unfinished contraction is discarded; it must not be stored as a
    // completed repetition with an artificial end boundary.
    m_repetitionDetector.reset();
    m_inContraction = false;
    m_currentRepForces.clear();
    m_currentRepTimes.clear();

    updateUnitSelection();
    m_btnReadManual->setEnabled(true);
    m_btnFileSave->setEnabled(true);
    m_btnFileLoad->setEnabled(true);
    m_btnReset->setEnabled(true);
    m_btnStartStop->setText("START");
    gui::navigation::configureButton(*m_btnStartStop, gui::navigation::ButtonRole::Primary,
        QStringLiteral("media-playback-start"), QStyle::SP_MediaPlay);
    m_lblStatus->setText("Status: ZATRZYMANO");
    m_lblStatus->setStyleSheet("color: orange; font-weight: bold;");
    if (!journalFlushed) {
        const QString journalError = m_sampleJournalWriter.errorString();
        m_lblStatus->setText(journalError.isEmpty()
            ? tr("Status: BŁĄD ZAPISU DZIENNIKA — sprawdź miejsce na dysku")
            : tr("Status: BŁĄD ZAPISU DZIENNIKA — %1").arg(journalError));
    } else if (!journalRestored) {
        m_lblStatus->setText(tr("Status: dziennik zapisany, ale odtworzenie sesji wymaga kontroli"));
    } else {
        quint64 totalDropped = 0;
        {
            std::lock_guard<std::mutex> lock(m_measurementQueueMutex);
            totalDropped = m_totalDroppedMeasurementSamples;
        }
        if (totalDropped != 0)
            m_lblStatus->setText(tr("Status: ZATRZYMANO — pominięto %1 klatek GUI; pełny strumień zapisano w dzienniku")
                                     .arg(static_cast<qulonglong>(totalDropped)));
    }
    
    std::cout << "[DEBUG] stopMeasurement: emit measurementStopped" << std::endl;
    emit measurementStopped();
    
    std::cout << "[DEBUG] stopMeasurement END" << std::endl;
}

bool MeasurementTab::hasSessionContent() const
{
    return !m_recordedSamples.isEmpty() || !m_completedSeriesStats.isEmpty() ||
        !m_rawForceBuffer.isEmpty() || !m_sampleJournalPath.isEmpty() ||
        m_sampleJournalWriter.isAccepting() || m_sampleJournalFailed;
}

void MeasurementTab::requestResetSession()
{
    if (m_resetConfirmationActive) return;
    if (m_isMeasuring) {
        QMessageBox::warning(this, tr("Pomiar w toku"), tr("Zatrzymaj pomiar przed resetem sesji."));
        return;
    }
    const QScopedValueRollback<bool> confirming(m_resetConfirmationActive, true);
    if (hasSessionContent()) {
        const QString patient = m_patientId;
        const QString session = m_activeSessionId;
        const QString journal = m_sampleJournalPath;
        const auto sampleCount = m_recordedSamples.size();
        const auto rawCount = m_rawForceBuffer.size();
        const int series = m_currentSeries, repetition = m_currentRepInSeries;
        if (!gui::confirmDestructiveAction(this, tr("Reset sesji"),
                tr("Wyczyścić dane bieżącej sesji z widoku?"),
                tr("Przed resetem zapisz potrzebne wyniki. Zapisane pliki sesji pozostają na dysku.")))
            return;
        // A modal dialog may process queued session or patient changes.
        if (m_isMeasuring || patient != m_patientId || session != m_activeSessionId ||
            journal != m_sampleJournalPath || sampleCount != m_recordedSamples.size() ||
            rawCount != m_rawForceBuffer.size() || series != m_currentSeries ||
            repetition != m_currentRepInSeries)
            return;
    }
    resetSession();
}

void MeasurementTab::resetSession()
{
    stopMeasurement();
    
    m_currentSeries = 1;
    m_currentRepInSeries = 0;
    m_totalReps = 0;
    m_sessionStartTime = 0;
    m_sessionElapsedTimer.invalidate();
    m_sessionElapsedOffsetSeconds = 0.0;
    m_hasDeviceTimestampOrigin = false;
    m_deviceTimestampOriginMs = 0;
    
    m_rawForceBuffer.clear();
    m_timeBuffer.clear();
    m_recordedSamples.clear();
    closeSampleJournal();
    m_sampleJournalPath.clear();
    m_activeSessionId.clear();
    m_journalNextSequence.store(1, std::memory_order_release);
    m_journalAdmission.store(false, std::memory_order_release);
    m_sampleJournalFailed = false;
    {
        std::lock_guard<std::mutex> lock(m_measurementQueueMutex);
        m_totalDroppedMeasurementSamples = 0;
        m_droppedMeasurementSamples = 0;
    }
    m_currentRepForces.clear();
    m_currentRepTimes.clear();
    m_completedSeriesStats.clear();
    
    m_inContraction = false;
    m_repetitionDetector.reset();
    m_repStartForce = 0;
    m_repPeakForce = 0;
    m_repStartTime = 0;
    m_repPeakTime = 0;
    
    m_forcePlot->clearData();
    m_lblCurrentForce->setText(tr("Aktualny odczyt: —"));
    m_forceBar->setValue(0);
    m_forceBar->setFormat(QStringLiteral("—"));
    m_lblStatus->setText("Status: GOTOWY");
    m_lblStatus->setStyleSheet("color: blue; font-weight: bold;");
    m_lblSeriesInfo->setText("Seria: 0/3 | Powtórzenia: 0/8");
    m_seriesProgress->setValue(0);
    
    m_statsTable->setRowCount(0);
    m_rawTable->setRowCount(0);
    m_rawTableLastSequence = 0;
    m_lastRawTableRefreshMs = -100;
    updateUnitSelection();
}

void MeasurementTab::simulateSensorData()
{
    // Symulacja realistycznego sygnału z czujnika tensometrycznego
    // Pacjent wykonuje naciągnięcia lateksowej taśmy
    
    static double simTime = 0;
    static int simPhase = 0;  // 0: relaks, 1: narastanie, 2: szczyt, 3: opadanie
    static double peakTarget = 0;
    
    double dt = 1.0 / m_sampleRate;
    simTime += dt;
    
    double baseForce = 2.0;  // Siła spoczynkowa
    double noise = (QRandomGenerator::global()->bounded(100) - 50) / 50.0;  // ±1N szum
    
    if (!m_inContraction && QRandomGenerator::global()->bounded(100) < 5) {
        // Rozpocznij symulowane powtórzenie
        m_inContraction = true;
        m_repStartTime = simTime;
        m_repPeakForce = baseForce;
        peakTarget = m_targetForce * (0.7 + 0.3 * QRandomGenerator::global()->bounded(100) / 100.0);
        simPhase = 1;
    }
    
    double currentForce = baseForce;
    
    if (m_inContraction) {
        switch (simPhase) {
            case 1:  // Narastanie (0.3-0.6s)
                currentForce = baseForce + (peakTarget - baseForce) * ((simTime - m_repStartTime) / 0.4);
                if (currentForce >= peakTarget * 0.95) {
                    m_repPeakTime = simTime;
                    simPhase = 2;
                }
                break;
            case 2:  // Szczyt (0.2-0.4s)
                currentForce = peakTarget + noise * 2;
                if (simTime - m_repPeakTime > 0.3) {
                    simPhase = 3;
                }
                break;
            case 3:  // Opadanie (0.3-0.6s)
                currentForce = peakTarget * (1.0 - (simTime - m_repPeakTime) / 0.4);
                if (currentForce <= baseForce + 2) {
                    m_inContraction = false;
                    simPhase = 0;
                }
                break;
        }
    }
    
    currentForce += noise;
    // Usunięto ograniczenie do 0 - pozwalamy na wartości ujemne dla rozciągania
    // if (currentForce < 0) currentForce = 0;
    
    readSingleSample(currentForce, static_cast<std::uint32_t>(simTime * 1000.0));
}

void MeasurementTab::readSingleSample(double forceValue, std::uint32_t deviceTimestampMs,
                                       std::int32_t rawValue, bool hasRawValue,
                                       double calibratedMassKg, bool hasCalibratedMass)
{
    if (!std::isfinite(forceValue)) return;

    ensureCurrentSeriesInitialized();
    if (m_sessionStartTime <= 0.0 || !m_sessionElapsedTimer.isValid())
        ensureSessionClockStarted();

    // Plot and archive against the sensor's acquisition clock, not GUI
    // callback arrival time. A queued GUI batch may contain many old samples;
    // using the host clock here would compress them into a visible step.
    if (!m_hasDeviceTimestampOrigin) {
        m_deviceTimestampOriginMs = deviceTimestampMs;
        m_hasDeviceTimestampOrigin = true;
    }
    const std::uint32_t deviceElapsedMs = deviceTimestampMs - m_deviceTimestampOriginMs;
    const double currentTime = m_sessionElapsedOffsetSeconds +
                               static_cast<double>(deviceElapsedMs) / 1000.0;

    m_rawForceBuffer.append(forceValue);
    m_timeBuffer.append(currentTime);

    RecordedMeasurementSample recorded;
    recorded.sequence = static_cast<quint64>(m_recordedSamples.size()) + 1;
    recorded.timestampUnixMs = QDateTime::currentMSecsSinceEpoch();
    recorded.deviceTimestampMs = deviceTimestampMs;
    recorded.elapsedTimeSeconds = currentTime;
    recorded.value = forceValue;
    recorded.rawValue = rawValue;
    recorded.hasRawValue = hasRawValue;
    recorded.calibratedMassKg = calibratedMassKg;
    recorded.hasCalibratedMass = hasCalibratedMass && std::isfinite(calibratedMassKg);
    recorded.unit = m_showRawValues ? "count" : "N";
    recorded.source = "desktop-hx711";
    recorded.quality = "valid";
    m_recordedSamples.append(recorded);
    // A one-shot capture also fixes the session's unit. Do this only on
    // the first sample, not on every high-frequency GUI batch.
    if (m_recordedSamples.size() == 1) updateUnitSelection();
    // The acquisition CommitHook has admitted this sample to the bounded journal queue;
    // the writer batches fsync operations to avoid blocking the 80 SPS reader.

    // Keep the acquisition path free of per-sample widget mutations.
    // The table is refreshed in updateRawTableBatch() at a bounded 10 Hz.
    constexpr int liveBufferCapacity = 10000;
    if (m_rawForceBuffer.size() > liveBufferCapacity)
        m_rawForceBuffer.remove(0, m_rawForceBuffer.size() - liveBufferCapacity);
    if (m_timeBuffer.size() > liveBufferCapacity)
        m_timeBuffer.remove(0, m_timeBuffer.size() - liveBufferCapacity);

    if (!m_showRawValues) {
        biofeedback::training::RepetitionRecord repetition;
        if (m_repetitionDetector.process(deviceTimestampMs, forceValue, true, repetition)) {
            m_lastCompletedRepetition = repetition;
            m_currentRepForces.clear();
            m_currentRepTimes.clear();
            for (const auto& sample : repetition.samples) {
                const std::uint32_t elapsedMs = sample.timestampMs - repetition.startTimestampMs;
                m_currentRepForces.append(sample.forceN);
                m_currentRepTimes.append(static_cast<double>(elapsedMs) / 1000.0);
            }
            if (!repetition.samples.empty()) {
                m_repStartForce = repetition.samples.front().forceN;
                m_repPeakForce = repetition.peakForceN;
                m_repStartTime = 0.0;
                m_repPeakTime = static_cast<double>(repetition.timeToPeakMs) / 1000.0;
                calculateRepetitionStats();
            }
            m_currentRepForces.clear();
            m_currentRepTimes.clear();
        }
    }

    // Feed every acquired sample into the bounded plot model. Its own
    // 16 ms repaint timer coalesces painting to ~60 Hz without losing peaks.
    if (m_forcePlot)
        m_forcePlot->addSample(forceValue, currentTime);

    // Persist/retain every sample and run repetition detection at acquisition
    // cadence; text controls and the raw table are refreshed at ~60 Hz or less.
    static constexpr qint64 LiveUiIntervalMs = 16;
    const qint64 elapsedMs = m_sessionElapsedTimer.elapsed();
    if (elapsedMs - m_lastLiveUiRefreshMs >= LiveUiIntervalMs) {
        m_lastLiveUiRefreshMs = elapsedMs;
        emit newForceSample(forceValue, currentTime, m_showRawValues);
        updateLiveDisplay(forceValue);
        updateRawTableBatch();
        if (m_rawBox)
            m_rawBox->setTitle(tr("Surowe dane (ostatnie 100 z %1 próbek)")
                                   .arg(m_recordedSamples.size()));
    }
}

void MeasurementTab::updateRawTableBatch(bool force)
{
    if (!m_rawTable || m_recordedSamples.isEmpty()) return;

    const qint64 elapsedMs = static_cast<qint64>(
        m_sessionElapsedTimer.isValid() ? m_sessionElapsedTimer.elapsed() : 0);
    if (!force && elapsedMs - m_lastRawTableRefreshMs < 100) return;

    const quint64 totalSamples = static_cast<quint64>(m_recordedSamples.size());
    if (m_rawTableLastSequence > totalSamples) {
        m_rawTable->setRowCount(0);
        m_rawTableLastSequence = 0;
    }

    // If the GUI was stalled, rebuild only the visible tail instead of replaying
    // an arbitrarily large table backlog. The full sample stream remains intact.
    const quint64 firstVisible = totalSamples > 100 ? totalSamples - 100 : 0;
    if (m_rawTableLastSequence < firstVisible) {
        m_rawTable->setRowCount(0);
        m_rawTableLastSequence = firstVisible;
    }

    if (m_rawTableLastSequence == totalSamples) {
        m_lastRawTableRefreshMs = elapsedMs;
        return;
    }

    m_rawTable->setUpdatesEnabled(false);
    for (quint64 index = m_rawTableLastSequence; index < totalSamples; ++index) {
        const auto& sample = m_recordedSamples.at(static_cast<int>(index));
        const int row = m_rawTable->rowCount();
        m_rawTable->insertRow(row);
        m_rawTable->setItem(row, 0, new QTableWidgetItem(
            QString::number(sample.elapsedTimeSeconds, 'f', 3)));
        const double displayed = m_showRawValues ? sample.value
            : (m_currentUnit == ForceUnit::Kilograms ? sample.value / 9.80665 : sample.value);
        m_rawTable->setItem(row, 1, new QTableWidgetItem(
            QString::number(displayed, 'f', 2)));
    }
    while (m_rawTable->rowCount() > 100)
        m_rawTable->removeRow(0);
    m_rawTable->setUpdatesEnabled(true);
    m_rawTable->scrollToBottom();
    m_rawTableLastSequence = totalSamples;
    m_lastRawTableRefreshMs = elapsedMs;
}

void MeasurementTab::updateLiveDisplay(double force)
{
    if (!std::isfinite(force)) return;

    double displayForce = force;
    QString unitLabel = "N";
    if (m_showRawValues) {
        unitLabel = "ADC";
    } else if (m_currentUnit == ForceUnit::Kilograms) {
        displayForce = force / 9.80665;
        unitLabel = "kgf";
    }

    m_lblCurrentForce->setText(
        QString("Aktualny odczyt: %1 %2").arg(displayForce, 0, 'f', 1).arg(unitLabel));
    m_forceBar->setValue(static_cast<int>(displayForce));
    m_forceBar->setFormat(QString("%v %1").arg(unitLabel));

}

void MeasurementTab::calculateRepetitionStats()
{
    if (m_currentRepForces.size() < 3 ||
        m_currentRepForces.size() != m_currentRepTimes.size())
        return;

    ensureCurrentSeriesInitialized();
    if (m_completedSeriesStats.isEmpty() || m_currentSeries > 3)
        return;

    m_currentRepStats = RepetitionStats();
    m_currentRepStats.repNumber = m_currentRepInSeries + 1;
    m_currentRepStats.peakForce = m_repPeakForce;
    m_currentRepStats.biomechanicalData.repNumber = m_currentRepStats.repNumber;
    m_currentRepStats.biomechanicalData.startTime = m_lastCompletedRepetition.startTimestampMs;
    m_currentRepStats.biomechanicalData.endTime = m_lastCompletedRepetition.endTimestampMs;
    m_currentRepStats.biomechanicalData.peakTime =
        m_lastCompletedRepetition.startTimestampMs + m_lastCompletedRepetition.timeToPeakMs;
    m_currentRepStats.biomechanicalData.startForce = m_repStartForce;
    m_currentRepStats.biomechanicalData.peakForce = m_repPeakForce;
    m_currentRepStats.biomechanicalData.endForce = m_lastCompletedRepetition.samples.empty()
        ? 0.0 : m_lastCompletedRepetition.samples.back().forceN;
    m_currentRepStats.biomechanicalData.samples.reserve(
        m_lastCompletedRepetition.samples.size());
    for (const auto& sample : m_lastCompletedRepetition.samples) {
        m_currentRepStats.biomechanicalData.samples.emplace_back(
            sample.timestampMs, sample.forceN);
    }

    Formulas biomechanicalFormulas(
        m_elasticConstantInput ? m_elasticConstantInput->value() : 0.0,
        m_patientMassInput ? m_patientMassInput->value() : 0.0);
    m_currentRepStats.biomechanicalParams =
        biomechanicalFormulas.calculateRepParams(m_currentRepStats.biomechanicalData);

    m_currentRepStats.timeToPeak =
        static_cast<double>(m_lastCompletedRepetition.timeToPeakMs) / 1000.0;
    if (m_currentRepStats.timeToPeak > 0.0) {
        m_currentRepStats.riseRate =
            (m_repPeakForce - m_repStartForce) / m_currentRepStats.timeToPeak;
    }

    // Average force decay rate from the peak to the first post-peak
    // sample at or below 10% of peak force.
    double fallEndTime = m_repPeakTime;
    double fallEndForce = m_repPeakForce;
    for (int i = 0; i < m_currentRepForces.size(); ++i) {
        if (m_currentRepTimes[i] > m_repPeakTime &&
            m_currentRepForces[i] <= m_repPeakForce * 0.1) {
            fallEndTime = m_currentRepTimes[i];
            fallEndForce = m_currentRepForces[i];
            break;
        }
    }
    if (fallEndTime > m_repPeakTime) {
        m_currentRepStats.fallRate =
            (m_repPeakForce - fallEndForce) / (fallEndTime - m_repPeakTime);
    }

    m_currentRepStats.duration =
        static_cast<double>(m_lastCompletedRepetition.durationMs) / 1000.0;
    const double repetitionEndTime = m_timeBuffer.isEmpty() ? 0.0 : m_timeBuffer.last();
    m_currentRepStats.endTime = repetitionEndTime;
    m_currentRepStats.startTime = repetitionEndTime - m_currentRepStats.duration;

    const double thresholdTop = m_repPeakForce * 0.92;
    double timeInTop = 0.0;
    for (int i = 1; i < m_currentRepForces.size(); ++i) {
        if (m_currentRepForces[i] >= thresholdTop &&
            m_currentRepForces[i - 1] >= thresholdTop) {
            timeInTop += m_currentRepTimes[i] - m_currentRepTimes[i - 1];
        }
    }
    m_currentRepStats.timeInTop8pct = timeInTop;

    const double thresholdBottom = m_repPeakForce * 0.08;
    double timeInBottom = 0.0;
    for (int i = 1; i < m_currentRepForces.size(); ++i) {
        if (m_currentRepForces[i] <= thresholdBottom &&
            m_currentRepForces[i - 1] <= thresholdBottom) {
            timeInBottom += m_currentRepTimes[i] - m_currentRepTimes[i - 1];
        }
    }
    m_currentRepStats.timeInBottom8pct = timeInBottom;
    m_currentRepStats.areaUnderCurve =
        calculateAreaUnderCurve(m_currentRepForces, m_currentRepTimes);

    if (m_currentRepStats.duration > 0.0) {
        m_currentRepStats.avgForce =
            m_currentRepStats.areaUnderCurve / m_currentRepStats.duration;
    }
    QVector<double> sortedForces = m_currentRepForces;
    std::sort(sortedForces.begin(), sortedForces.end());
    m_currentRepStats.medianForce = calculateMedian(sortedForces);
    m_currentRepStats.modeForce = calculateMode(m_currentRepForces);
    m_currentRepStats.isValid = true;

    SeriesStats& currentSeries = m_completedSeriesStats.last();
    currentSeries.reps.append(m_currentRepStats);

    SeriesData biomechanicalSeries;
    biomechanicalSeries.seriesNumber = currentSeries.seriesNumber;
    biomechanicalSeries.startTime =
        currentSeries.reps.first().biomechanicalData.startTime;
    biomechanicalSeries.endTime =
        currentSeries.reps.last().biomechanicalData.endTime;
    biomechanicalSeries.reps.reserve(
        static_cast<std::size_t>(currentSeries.reps.size()));
    for (const auto& rep : currentSeries.reps)
        biomechanicalSeries.reps.push_back(rep.biomechanicalData);
    currentSeries.biomechanicalParams =
        biomechanicalFormulas.calculateAllParams(biomechanicalSeries);

    // Keep the ordinary series summary current even when the operator stops
    // before completing all eight repetitions.
    currentSeries.avgPeakForce = 0.0;
    currentSeries.impulseTotal = 0.0;
    currentSeries.avgRiseRate = 0.0;
    currentSeries.avgFallRate = 0.0;
    QVector<double> peakForces;
    for (const auto& rep : currentSeries.reps) {
        currentSeries.avgPeakForce += rep.peakForce;
        currentSeries.impulseTotal += rep.areaUnderCurve;
        currentSeries.avgRiseRate += rep.riseRate;
        currentSeries.avgFallRate += rep.fallRate;
        peakForces.append(rep.peakForce);
    }
    const double repCount = static_cast<double>(currentSeries.reps.size());
    currentSeries.avgPeakForce /= repCount;
    currentSeries.avgRiseRate /= repCount;
    currentSeries.avgFallRate /= repCount;
    currentSeries.medianPeakForce = calculateMedian(peakForces);
    currentSeries.totalWork = currentSeries.biomechanicalParams.W_total;
    if (currentSeries.reps.size() >= 2 &&
        currentSeries.reps.first().peakForce > 0.0) {
        const double firstPeak = currentSeries.reps.first().peakForce;
        const double lastPeak = currentSeries.reps.last().peakForce;
        currentSeries.fatigueIndex = ((firstPeak - lastPeak) / firstPeak) * 100.0;
    }
    const double seriesDuration =
        currentSeries.reps.last().endTime - currentSeries.reps.first().startTime;
    currentSeries.seriesSpeed = seriesDuration > 0.0
        ? repCount / seriesDuration : 0.0;

    double variance = 0.0;
    for (double peak : peakForces) {
        const double difference = peak - currentSeries.avgPeakForce;
        variance += difference * difference;
    }
    variance /= repCount;
    const double stdDev = std::sqrt(variance);
    currentSeries.consistencyScore = currentSeries.avgPeakForce > 0.0
        ? std::max(0.0, 100.0 -
            (stdDev / currentSeries.avgPeakForce) * 100.0) : 0.0;

    emit repetitionCompleted(m_currentSeries, m_currentRepStats.repNumber, m_currentRepStats);
    updateStatsTable();
    ++m_currentRepInSeries;

    // Recompute both the selected set and whole-session metrics after every
    // completed repetition, not only after changing calibration inputs.
    recalculateBiomechanicalResults();

    if (m_currentRepInSeries >= 8) {
        emit seriesCompleted(m_currentSeries, currentSeries);
        m_currentRepInSeries = 0;
        ++m_currentSeries;
        if (m_currentSeries > 3) {
            // Stop acquisition before notifying listeners that the session
            // is complete, so no post-protocol samples can enter the journal.
            stopMeasurement();
            emit sessionFinished(m_completedSeriesStats);
            m_lblStatus->setText(tr("Status: SESJA ZAKOŃCZONA"));
            m_lblStatus->setStyleSheet("color: green; font-weight: bold;");
        } else {
            m_lblStatus->setText(
                QString("Status: PRZERWA - ZA CHWILĘ SERIA %1").arg(m_currentSeries));
        }
    }
    updateSeriesProgress();
}

void MeasurementTab::recalculateBiomechanicalResults()
{
    const double elasticConstant = m_elasticConstantInput
        ? m_elasticConstantInput->value() : 0.0;
    const double patientMass = m_patientMassInput
        ? m_patientMassInput->value() : 0.0;
    Formulas formulas(elasticConstant, patientMass);
    std::vector<SeriesData> sessionSeries;
    sessionSeries.reserve(static_cast<std::size_t>(m_completedSeriesStats.size()));

    for (auto& seriesStats : m_completedSeriesStats) {
        if (seriesStats.reps.isEmpty()) {
            seriesStats.biomechanicalParams = BiomechanicalParams();
            continue;
        }

        SeriesData seriesData;
        seriesData.seriesNumber = seriesStats.seriesNumber;
        seriesData.startTime = seriesStats.reps.first().biomechanicalData.startTime;
        seriesData.endTime = seriesStats.reps.last().biomechanicalData.endTime;
        seriesData.reps.reserve(static_cast<std::size_t>(seriesStats.reps.size()));
        for (auto& repetition : seriesStats.reps) {
            repetition.biomechanicalParams =
                formulas.calculateRepParams(repetition.biomechanicalData);
            seriesData.reps.push_back(repetition.biomechanicalData);
        }
        seriesStats.biomechanicalParams = formulas.calculateAllParams(seriesData);
        sessionSeries.push_back(std::move(seriesData));
    }

    m_sessionBiomechanicalParams = formulas.calculateSessionParams(sessionSeries);
    updateBiomechanicalTable();
}

void MeasurementTab::updateBiomechanicalTable()
{
    if (!m_biomechTable) return;
    m_biomechTable->setRowCount(static_cast<int>(BiomechanicalParams::ParameterCount));

    int selectedIndex = m_completedSeriesStats.isEmpty()
        ? -1 : m_completedSeriesStats.size() - 1;
    if (m_biomechSeriesSelector) {
        const QVariant previousData = m_biomechSeriesSelector->currentData();
        const int previous = previousData.isValid() ? previousData.toInt() : selectedIndex;
        const QSignalBlocker blocker(m_biomechSeriesSelector);
        m_biomechSeriesSelector->clear();
        m_biomechSeriesSelector->addItem(tr("Cała sesja"), -1);
        for (int i = 0; i < m_completedSeriesStats.size(); ++i) {
            m_biomechSeriesSelector->addItem(
                tr("Seria %1").arg(m_completedSeriesStats[i].seriesNumber), i);
        }
        const int previousIndex = m_biomechSeriesSelector->findData(previous);
        m_biomechSeriesSelector->setCurrentIndex(
            previousIndex >= 0 ? previousIndex : 0);
        selectedIndex = m_biomechSeriesSelector->currentData().toInt();
    }

    const BiomechanicalParams* result = selectedIndex < 0
        ? &m_sessionBiomechanicalParams
        : (selectedIndex < m_completedSeriesStats.size()
            ? &m_completedSeriesStats[selectedIndex].biomechanicalParams : nullptr);
    const auto values = result ? result->values()
                               : std::array<double, BiomechanicalParams::ParameterCount>{};

    for (std::size_t i = 0; i < BiomechanicalParams::ParameterCount; ++i) {
        const auto status = result
            ? result->availabilityAt(i)
            : ParameterAvailability::InsufficientData;
        QString statusText;
        switch (status) {
        case ParameterAvailability::Available:
            statusText = i == 54 ? tr("Heurystyka (niezwalidowana)")
                : BiomechanicalParams::isElasticModelDerived(i)
                    ? tr("Oszacowano (model Hooke'a) — sztywność niezwalidowana") : tr("Obliczono");
            break;
        case ParameterAvailability::RequiresCalibration: statusText = tr("Wymaga kalibracji"); break;
        case ParameterAvailability::RequiresAdditionalSensor: statusText = tr("Wymaga dodatkowego czujnika"); break;
        case ParameterAvailability::RequiresHistory: statusText = tr("Wymaga historii"); break;
        case ParameterAvailability::InvalidInput: statusText = tr("Nieprawidłowe dane"); break;
        case ParameterAvailability::InsufficientData:
        default: statusText = tr("Brak wystarczających danych"); break;
        }

        QString valueText = QString::fromUtf8("—");
        if (result && status == ParameterAvailability::Available) {
            if (std::isfinite(values[i]))
                valueText = QString::number(values[i], 'g', 8);
            else
                statusText = tr("Nieprawidłowy wynik");
        }

        const int row = static_cast<int>(i);
        m_biomechTable->setItem(row, 0,
            new QTableWidgetItem(QString("%1. %2").arg(row + 1)
                .arg(QString::fromLatin1(BiomechanicalParams::parameterName(i)))));
        m_biomechTable->setItem(row, 1, new QTableWidgetItem(valueText));
        m_biomechTable->setItem(row, 2,
            new QTableWidgetItem(QString::fromUtf8(BiomechanicalParams::parameterUnit(i))));
        m_biomechTable->setItem(row, 3, new QTableWidgetItem(statusText));
        QString definition = QString::fromUtf8(BiomechanicalParams::parameterDefinition(i));
        if (BiomechanicalParams::isElasticModelDerived(i)) {
            if (!definition.isEmpty()) definition += QStringLiteral("\n");
            definition += tr("Oszacowanie liniowego modelu sprężystego na podstawie siły i sztywności. "
                             "Nie jest to bezpośredni pomiar ruchu kończyny ani energii metabolicznej. "
                             "Sztywność podana przez operatora wymaga niezależnej walidacji.");
        }
        if (!definition.isEmpty())
            for (int column = 0; column < 4; ++column)
                m_biomechTable->item(row, column)->setToolTip(definition);
    }
}

void MeasurementTab::updateStatsTable()
{
    std::cout << "[DEBUG] updateStatsTable START: m_currentSeries=" << m_currentSeries 
              << " m_currentRepStats.repNumber=" << m_currentRepStats.repNumber << std::endl;
    
    m_statsTable->setRowCount(m_statsTable->rowCount() + 1);
    int row = m_statsTable->rowCount() - 1;
    
    const auto& stats = m_currentRepStats;
    
    m_statsTable->setItem(row, 0, new QTableWidgetItem(QString::number(m_currentSeries)));
    m_statsTable->setItem(row, 1, new QTableWidgetItem(QString::number(stats.repNumber)));
    m_statsTable->setItem(row, 2, new QTableWidgetItem(QString::number(stats.peakForce, 'f', 2)));
    m_statsTable->setItem(row, 3, new QTableWidgetItem(QString::number(stats.timeToPeak, 'f', 3)));
    m_statsTable->setItem(row, 4, new QTableWidgetItem(QString::number(stats.riseRate, 'f', 2)));
    m_statsTable->setItem(row, 5, new QTableWidgetItem(QString::number(stats.fallRate, 'f', 2)));
    m_statsTable->setItem(row, 6, new QTableWidgetItem(QString::number(stats.timeInTop8pct, 'f', 3)));
    m_statsTable->setItem(row, 7, new QTableWidgetItem(QString::number(stats.timeInBottom8pct, 'f', 3)));
    m_statsTable->setItem(row, 8, new QTableWidgetItem(QString::number(stats.areaUnderCurve, 'f', 2)));
    m_statsTable->setItem(row, 9, new QTableWidgetItem(QString::number(stats.avgForce, 'f', 2)));
    m_statsTable->setItem(row, 10, new QTableWidgetItem(QString::number(stats.medianForce, 'f', 2)));
    m_statsTable->setItem(row, 11, new QTableWidgetItem(QString::number(stats.modeForce, 'f', 2)));
    
    m_statsTable->scrollToBottom();
    
    std::cout << "[DEBUG] updateStatsTable END" << std::endl;
}

void MeasurementTab::updateSeriesProgress()
{
    std::cout << "[DEBUG] updateSeriesProgress: m_currentSeries=" << m_currentSeries 
              << " m_currentRepInSeries=" << m_currentRepInSeries << std::endl;
    
    int totalReps = (m_currentSeries - 1) * 8 + m_currentRepInSeries;
    m_seriesProgress->setValue(totalReps);
    m_lblSeriesInfo->setText(QString("Seria: %1/3 | Powtórzenia: %2/8")
                             .arg(qMin(m_currentSeries, 3))
                             .arg(m_currentRepInSeries));
}

double MeasurementTab::calculateMedian(const QVector<double>& values) const
{
    if (values.isEmpty()) return 0;
    
    QVector<double> sorted = values;
    std::sort(sorted.begin(), sorted.end());
    
    int n = sorted.size();
    if (n % 2 == 0) {
        return (sorted[n/2 - 1] + sorted[n/2]) / 2.0;
    } else {
        return sorted[n/2];
    }
}

double MeasurementTab::calculateMode(const QVector<double>& values) const
{
    if (values.isEmpty()) return 0;
    
    // Histogram z 10 przedziałami
    double minVal = *std::min_element(values.begin(), values.end());
    double maxVal = *std::max_element(values.begin(), values.end());
    double range = maxVal - minVal;
    if (range <= 0) return minVal;
    
    double binSize = range / 10.0;
    QMap<int, int> histogram;
    
    for (double v : values) {
        int bin = qBound(0, static_cast<int>((v - minVal) / binSize), 9);
        histogram[bin]++;
    }
    
    // Znajdź najczęstszy przedział
    int maxBin = 0;
    int maxCount = 0;
    for (auto it = histogram.begin(); it != histogram.end(); ++it) {
        if (it.value() > maxCount) {
            maxCount = it.value();
            maxBin = it.key();
        }
    }
    
    return minVal + maxBin * binSize + binSize / 2.0;
}

double MeasurementTab::calculateAreaUnderCurve(const QVector<double>& forces, 
                                               const QVector<double>& times) const
{
    if (forces.size() < 2 || times.size() < 2) return 0;
    
    double area = 0;
    for (int i = 1; i < forces.size(); ++i) {
        double dt = times[i] - times[i-1];
        double avgForce = (forces[i] + forces[i-1]) / 2.0;
        area += avgForce * dt;
    }
    
    return area;
}

SeriesStats MeasurementTab::analyzeSeries(int seriesIndex) const
{
    if (seriesIndex < 1 || seriesIndex > m_completedSeriesStats.size()) {
        return SeriesStats();
    }
    return m_completedSeriesStats[seriesIndex - 1];
}

QVector<SeriesStats> MeasurementTab::getAllSeriesStats() const
{
    return m_completedSeriesStats;
}

QJsonObject MeasurementTab::buildSharedSessionRecord(const QString& patientUuid) const
{
    if (patientUuid.isEmpty() || m_activeSessionId.isEmpty() || m_recordedSamples.isEmpty())
        return {};

    QJsonArray samples;
    for (const RecordedMeasurementSample& sample : m_recordedSamples) {
        samples.append(QJsonObject{
            {QStringLiteral("sequence"), static_cast<qint64>(sample.sequence)},
            {QStringLiteral("timestamp_unix_ms"), sample.timestampUnixMs},
            {QStringLiteral("device_timestamp_ms"), static_cast<qint64>(sample.deviceTimestampMs)},
            {QStringLiteral("elapsed_time_seconds"), sample.elapsedTimeSeconds},
            {QStringLiteral("value"), sample.value},
            {QStringLiteral("unit"), sample.unit},
            {QStringLiteral("raw_value"), sample.hasRawValue ? QJsonValue(sample.rawValue) : QJsonValue()},
            {QStringLiteral("has_raw_value"), sample.hasRawValue},
            {QStringLiteral("calibrated_mass_kg"), sample.calibratedMassKg},
            {QStringLiteral("has_calibrated_mass"), sample.hasCalibratedMass},
            {QStringLiteral("source"), sample.source},
            {QStringLiteral("quality"), sample.quality}
        });
    }

    QJsonArray seriesRecords;
    for (const SeriesStats& series : m_completedSeriesStats) {
        QJsonArray repetitions;
        for (const RepetitionStats& repetition : series.reps) {
            repetitions.append(QJsonObject{
                {QStringLiteral("repetition_number"), repetition.repNumber},
                {QStringLiteral("peak_force_n"), repetition.peakForce},
                {QStringLiteral("time_to_peak_seconds"), repetition.timeToPeak},
                {QStringLiteral("rise_rate_n_per_s"), repetition.riseRate},
                {QStringLiteral("fall_rate_n_per_s"), repetition.fallRate},
                {QStringLiteral("duration_seconds"), repetition.duration},
                {QStringLiteral("start_time_seconds"), repetition.startTime},
                {QStringLiteral("end_time_seconds"), repetition.endTime},
                {QStringLiteral("time_in_top_8_percent_seconds"), repetition.timeInTop8pct},
                {QStringLiteral("time_in_bottom_8_percent_seconds"), repetition.timeInBottom8pct},
                {QStringLiteral("impulse_ns"), repetition.areaUnderCurve},
                {QStringLiteral("mean_force_n"), repetition.avgForce},
                {QStringLiteral("median_force_n"), repetition.medianForce},
                {QStringLiteral("mode_force_n"), repetition.modeForce},
                {QStringLiteral("valid"), repetition.isValid}
            });
        }
        seriesRecords.append(QJsonObject{
            {QStringLiteral("series_number"), series.seriesNumber},
            {QStringLiteral("average_peak_force_n"), series.avgPeakForce},
            {QStringLiteral("median_peak_force_n"), series.medianPeakForce},
            {QStringLiteral("fatigue_index_percent"), series.fatigueIndex},
            {QStringLiteral("work_j"), series.totalWork},
            {QStringLiteral("average_rise_rate_n_per_s"), series.avgRiseRate},
            {QStringLiteral("average_fall_rate_n_per_s"), series.avgFallRate},
            {QStringLiteral("series_speed_reps_per_s"), series.seriesSpeed},
            {QStringLiteral("consistency_score_percent"), series.consistencyScore},
            {QStringLiteral("total_impulse_ns"), series.impulseTotal},
            {QStringLiteral("session_date"), series.sessionDate},
            {QStringLiteral("repetitions"), repetitions}
        });
    }

    const QDateTime startedAt = m_sessionStartTime > 0.0
        ? QDateTime::fromMSecsSinceEpoch(static_cast<qint64>(m_sessionStartTime * 1000.0), Qt::UTC)
        : QDateTime();
    const double elapsedSeconds = m_sessionElapsedTimer.isValid()
        ? m_sessionElapsedOffsetSeconds + m_sessionElapsedTimer.elapsed() / 1000.0
        : 0.0;

    return QJsonObject{
        {QStringLiteral("session_id"), m_activeSessionId},
        {QStringLiteral("patient_id"), patientUuid},
        {QStringLiteral("started_at"), startedAt.isValid()
            ? startedAt.toString(Qt::ISODateWithMs) : QString()},
        {QStringLiteral("finished_at"), QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs)},
        {QStringLiteral("status"), m_currentSeries > 3 ? QStringLiteral("completed") : QStringLiteral("stopped")},
        {QStringLiteral("target_force_n"), m_targetForce},
        {QStringLiteral("elapsed_seconds"), elapsedSeconds},
        {QStringLiteral("elastic_constant_n_per_m"), m_elasticConstantInput
            ? m_elasticConstantInput->value() : 0.0},
        {QStringLiteral("patient_mass_kg"), m_patientMassInput
            ? m_patientMassInput->value() : 0.0},
        {QStringLiteral("sample_count"), samples.size()},
        {QStringLiteral("samples"), samples},
        {QStringLiteral("series"), seriesRecords},
        {QStringLiteral("source_client"), QStringLiteral("desktop")}
    };
}

void MeasurementTab::onToggleMeasurement()
{
    if (m_isMeasuring) {
        stopMeasurement();
    } else {
        startMeasurement();
    }
}

void MeasurementTab::onReadSingleSample()
{
    // During an active session the asynchronous stream already records every
    // sample. Replaying the latest frame here would duplicate its timestamp,
    // distort the trace and reset repetition detection.
    if (m_isMeasuring) {
        m_lblStatus->setText(tr("Status: AKTYWNY POMIAR ZAPISUJE PRÓBKI AUTOMATYCZNIE"));
        m_lblStatus->setStyleSheet("color: blue; font-weight: bold;");
        return;
    }

    // Manual capture is a one-shot operation available only while idle.
    if (!m_serialPort || !m_serialPort->isConnected()) {
        m_lblStatus->setText(tr("Status: BRAK CZUJNIKA"));
        m_lblStatus->setStyleSheet("color: red; font-weight: bold;");
        return;
    }
    if (!m_lastSensorData.isValid || !m_lastSensorData.hasTimestamp) {
        m_lblStatus->setText(tr("Status: OCZEKIWANIE NA POPRAWNĄ PRÓBKĘ RAW Z CZASEM URZĄDZENIA"));
        m_lblStatus->setStyleSheet("color: orange; font-weight: bold;");
        return;
    }

    if (!freshSerialFrame(m_lastSensorArrivalNs, monotonicNowNs())) {
        m_lblStatus->setText(tr("Status: OCZEKIWANIE NA AKTUALNĄ PRÓBKĘ"));
        m_lblStatus->setStyleSheet("color: orange; font-weight: bold;");
        return;
    }

    if (m_lastSensorArrivalNs <= m_lastManualCaptureArrivalNs) {
        m_lblStatus->setText(tr("Status: OCZEKIWANIE NA NOWĄ PRÓBKĘ"));
        m_lblStatus->setStyleSheet("color: orange; font-weight: bold;");
        return;
    }

    double value = static_cast<double>(m_lastSensorData.value) * m_rawDisplayPolarity;
    double calibratedMassKg = 0.0;
    bool hasCalibratedMass = false;
    if (!m_showRawValues) {
        if (!rawToNewtons(m_lastSensorData.value, value)) {
            QMessageBox::warning(this, tr("Brak kalibracji"),
                tr("Nie można przeliczyć próbki. Sprawdź profil kalibracji w konfiguracji."));
            return;
        }
        calibratedMassKg = value / 9.80665;
        hasCalibratedMass = true;
    }
    if (!std::isfinite(value)) return;
    if (m_sessionStartTime <= 0.0) ensureSessionClockStarted();
    ensureCurrentSeriesInitialized();
    readSingleSample(value, m_lastSensorData.timestamp, m_lastSensorData.value, true,
                     calibratedMassKg, hasCalibratedMass);
    m_lastManualCaptureArrivalNs = m_lastSensorArrivalNs;
    m_lblStatus->setText(tr("Status: PRÓBKA ZAPISANA"));
    m_lblStatus->setStyleSheet("color: green; font-weight: bold;");
}

void MeasurementTab::onSelectionChanged()
{
    // Placeholder dla przyszłej funkcjonalności
}

void MeasurementTab::onSaveData()
{
    if (m_isMeasuring) {
        QMessageBox::warning(this, tr("Pomiar w toku"),
                             tr("Zatrzymaj pomiar przed zapisaniem wyników."));
        return;
    }
    const auto requireStatistics = [this] {
        const bool available = std::any_of(
            m_completedSeriesStats.cbegin(), m_completedSeriesStats.cend(),
            [](const SeriesStats& series) { return !series.reps.isEmpty(); });
        if (!available) {
            QMessageBox::warning(this, tr("Eksport statystyk"),
                tr("Brak wyników powtórzeń do zapisania w CSV."));
        }
        return available;
    };
    if (!requireStatistics()) return;
    const QString patient = m_patientId;
    const QString filename = QFileDialog::getSaveFileName(this, tr("Eksport statystyk pomiaru"),
        QStringLiteral("sesja_pomiarowa.csv"), tr("Pliki CSV (*.csv)"));
    if (filename.isEmpty() || m_isMeasuring || patient != m_patientId) return;
    if (!requireStatistics()) return;
    exportToCSV(filename);
}

void MeasurementTab::onLoadData()
{
    if (m_isMeasuring) {
        QMessageBox::warning(this, tr("Pomiar w toku"),
                             tr("Zatrzymaj pomiar przed wczytaniem innej sesji."));
        return;
    }
    if (hasSessionContent()) {
        QMessageBox::warning(this, tr("Import statystyk"),
            tr("Najpierw zapisz potrzebne wyniki i jawnie zresetuj bieżącą sesję. Import nie zastępuje niezapisanych danych."));
        return;
    }
    const QString patient = m_patientId;
    const QString filename = QFileDialog::getOpenFileName(this, tr("Wczytaj statystyki pomiaru"),
        QString(), tr("Pliki CSV (*.csv)"));
    if (filename.isEmpty() || m_isMeasuring || patient != m_patientId) return;
    importFromCSV(filename);
}

void MeasurementTab::onSaveMeasurementJSON()
{
    if (m_isMeasuring) {
        QMessageBox::warning(this, tr("Pomiar w toku"),
                             tr("Zatrzymaj pomiar przed zapisaniem wyników."));
        return;
    }
    const bool hasCompletedRepetition = std::any_of(
        m_completedSeriesStats.cbegin(), m_completedSeriesStats.cend(),
        [](const SeriesStats& series) { return !series.reps.isEmpty(); });
    if (!hasCompletedRepetition && m_recordedSamples.isEmpty()) {
        QMessageBox::warning(this, "Ostrzeżenie", "Brak zakończonych powtórzeń do zapisania.");
        return;
    }
    
    if (m_patientId.isEmpty()) {
        QMessageBox::warning(this, "Ostrzeżenie", "Najpierw ustaw ID pacjenta!");
        return;
    }
    
    // Utwórz katalog dla pacjenta jeśli nie istnieje
    QString dataDir = biofeedback::runtime::patientDirectory(m_patientId);
    QDir dir;
    if (!dir.exists(dataDir)) {
        dir.mkpath(dataDir);
    }
    
    // Generuj nazwę pliku z datą i numerem sesji
    QString timestamp = QDateTime::currentDateTime().toString("yyyy-MM-dd_hh-mm-ss");
    int sessionNum = m_patientSessions.size() + 1;
    QString filename = dataDir + "/pomiar_" + timestamp + "_sesja" + QString::number(sessionNum) + ".json";
    
    if (!exportToJSON(filename)) return;
    
    // Dodaj do listy sesji pacjenta
    loadPatientTrends();
}

void MeasurementTab::onLoadMeasurementJSON()
{
    if (m_isMeasuring) {
        QMessageBox::warning(this, tr("Pomiar w toku"),
                             tr("Zatrzymaj pomiar przed wczytaniem innej sesji."));
        return;
    }
    if (hasSessionContent()) {
        QMessageBox::warning(this, tr("Import sesji"),
            tr("Najpierw zapisz potrzebne wyniki i jawnie zresetuj bieżącą sesję. Import nie zastępuje niezapisanych danych."));
        return;
    }
    const QString patient = m_patientId;
    const QString filename = QFileDialog::getOpenFileName(this, tr("Wczytaj sesję pomiarową"),
        QString(), tr("Pliki JSON (*.json)"));
    if (filename.isEmpty() || m_isMeasuring || patient != m_patientId) return;
    if (!importFromJSON(filename)) return;
    
    // Po wczytaniu, zaktualizuj trendy
    if (!m_patientId.isEmpty()) {
        loadPatientTrends();
    }
}

bool MeasurementTab::exportToCSV(const QString& filename)
{
    if (m_isMeasuring) return false;
    if (m_patientId.contains(',') || m_patientId.contains('\n') ||
        m_patientId.contains('\r') || m_patientId.contains('"')) {
        QMessageBox::warning(this, tr("Eksport statystyk"), tr("Identyfikator kartoteki nie pasuje do formatu CSV."));
        return false;
    }
    QSaveFile file(filename);
    file.setDirectWriteFallback(false);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QMessageBox::critical(this, "Błąd", "Nie można zapisać pliku: " + filename);
        return false;
    }
    
    QTextStream out(&file);
    out.setCodec("UTF-8");
    out << measurementcsv::header(true) << '\n';
    
    // Dane
    for (const auto& series : m_completedSeriesStats) {
        for (const auto& rep : series.reps) {
            out << m_patientId << ","
                << series.seriesNumber << ","
                << rep.repNumber << ","
                << rep.peakForce << ","
                << rep.timeToPeak << ","
                << rep.riseRate << ","
                << rep.fallRate << ","
                << rep.duration << ","
                << rep.startTime << ","
                << rep.endTime << ","
                << rep.timeInTop8pct << ","
                << rep.timeInBottom8pct << ","
                << rep.areaUnderCurve << ","
                << rep.avgForce << ","
                << rep.medianForce << ","
                << rep.modeForce << "\n";
        }
    }
    
    out.flush();
    if (out.status() != QTextStream::Ok) {
        QMessageBox::critical(this, tr("Eksport statystyk"), tr("Nie udało się zapisać danych CSV. Plik nie został zatwierdzony."));
        return false;
    }
    if (!file.commit()) {
        QMessageBox::critical(this, tr("Eksport statystyk"), tr("Nie udało się zatwierdzić pliku CSV."));
        return false;
    }
    QMessageBox::information(this, tr("Eksport statystyk"), tr("Zapisano plik CSV ze statystykami pomiaru."));
    return true;
}

bool MeasurementTab::importFromCSV(const QString& filename)
{
    if (m_isMeasuring) {
        QMessageBox::warning(this, tr("Pomiar w toku"),
                             tr("Zatrzymaj pomiar przed wczytaniem innej sesji."));
        return false;
    }
    if (hasSessionContent()) {
        QMessageBox::warning(this, tr("Import statystyk"),
            tr("Najpierw zapisz potrzebne wyniki i jawnie zresetuj bieżącą sesję. Import nie zastępuje niezapisanych danych."));
        return false;
    }
    QFile file(filename);
    if (!file.open(QIODevice::ReadOnly)) {
        QMessageBox::critical(this, tr("Import statystyk"), tr("Nie można otworzyć pliku CSV."));
        return false;
    }
    const QByteArray payload = file.read(measurementcsv::MaximumBytes + 1);
    QVector<measurementcsv::Row> rows;
    if (file.error() != QFileDevice::NoError || payload.size() > measurementcsv::MaximumBytes ||
        !file.atEnd() || !measurementcsv::parse(QString::fromUtf8(payload), m_patientId, rows)) {
        QMessageBox::warning(this, tr("Import statystyk"),
            tr("Plik nie jest poprawnym eksportem statystyk wybranej kartoteki. Nie zmieniono bieżących danych."));
        return false;
    }
    // Stage all rows before touching the session. CSV imports never select
    // another patient or create a synthetic sample stream.
    QVector<SeriesStats> staged;
    for (const auto& row : rows) {
        while (staged.size() < row.series) {
            SeriesStats series;
            series.seriesNumber = staged.size() + 1;
            staged.append(series);
        }
        const auto& v = row.metrics;
        RepetitionStats stats;
        stats.repNumber = row.repetition;
        stats.peakForce = v[0];
        stats.timeToPeak = v[1];
        stats.riseRate = v[2];
        stats.fallRate = v[3];
        stats.duration = v[4];
        stats.startTime = v[5];
        stats.endTime = v[6];
        stats.timeInTop8pct = v[7];
        stats.timeInBottom8pct = v[8];
        stats.areaUnderCurve = v[9];
        stats.avgForce = v[10];
        stats.medianForce = v[11];
        stats.modeForce = v[12];
        stats.isValid = true;
        staged[row.series - 1].reps.append(stats);
    }
    resetSession();
    m_completedSeriesStats = std::move(staged);
    for (const auto& series : m_completedSeriesStats) {
        for (const auto& rep : series.reps) {
            m_currentRepStats = rep;
            m_currentSeries = series.seriesNumber;
            m_currentRepInSeries = rep.repNumber;
            updateStatsTable();
        }
    }
    updateUnitSelection();
    updateSeriesProgress();
    QMessageBox::information(this, tr("Import statystyk"), tr("Wczytano statystyki CSV dla wybranej kartoteki."));
    return true;
}

bool MeasurementTab::exportToJSON(const QString& filename)
{
    if (m_isMeasuring) {
        QMessageBox::warning(this, tr("Pomiar w toku"),
                             tr("Zatrzymaj pomiar przed eksportem, aby zachować kompletny dziennik."));
        return false;
    }
    if (m_sampleJournalFailed) {
        QMessageBox::critical(this, tr("Dziennik wymaga odzyskania"),
                              tr("Eksport sesji został wstrzymany, ponieważ dziennik nie przeszedł pełnej kontroli zapisu lub odtworzenia. Zachowano plik dziennika do odzyskania."));
        return false;
    }

    MeasurementSession session;
    if (m_activeSessionId.isEmpty())
        m_activeSessionId = QUuid::createUuid().toString(QUuid::WithoutBraces);
    session.sessionId = m_activeSessionId;
    session.patientId = m_patientId;
    session.date = QDateTime::currentDateTime().toString("yyyy-MM-dd_hh-mm-ss");
    session.series = m_completedSeriesStats;
    session.samples = m_recordedSamples;
    session.elasticConstantNPerM = m_elasticConstantInput
        ? m_elasticConstantInput->value() : 0.0;
    session.patientMassKg = m_patientMassInput
        ? m_patientMassInput->value() : 0.0;

    const QByteArray payload = serializeSessionToJSON(session);
    QSaveFile file(filename);
    if (!file.open(QIODevice::WriteOnly) ||
        file.write(payload) != payload.size() ||
        !file.commit()) {
        QMessageBox::critical(this, tr("Błąd zapisu"),
                              tr("Nie można atomowo zapisać sesji: %1").arg(file.errorString()));
        return false;
    }
    QFile::setPermissions(filename, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    closeSampleJournal();
    if (m_sampleJournalFailed) {
        QMessageBox::warning(this, tr("Eksport zapisany"),
                             tr("Plik JSON został zapisany, ale dziennik źródłowy pozostawiono do odzyskania."));
        return true;
    }
    if (!m_sampleJournalPath.isEmpty()) {
        if (QFile::exists(m_sampleJournalPath) && !QFile::remove(m_sampleJournalPath)) {
            QMessageBox::warning(this, tr("Eksport zapisany"),
                                 tr("Plik JSON zapisano, ale nie udało się usunąć dziennika źródłowego."));
            return true;
        }
        m_sampleJournalPath.clear();
        m_activeSessionId.clear();
    }
    QMessageBox::information(this, tr("Sukces"), tr("Dane sesji zapisano do: %1").arg(filename));
    return true;
}

bool MeasurementTab::importFromJSON(const QString& filename)
{
    if (m_isMeasuring) {
        QMessageBox::warning(this, tr("Pomiar w toku"),
                             tr("Zatrzymaj pomiar przed wczytaniem innej sesji."));
        return false;
    }

    if (hasSessionContent()) {
        QMessageBox::warning(this, tr("Import sesji"),
            tr("Najpierw zapisz potrzebne wyniki i jawnie zresetuj bieżącą sesję. Import nie zastępuje niezapisanych danych."));
        return false;
    }

    QFile file(filename);
    if (!file.open(QIODevice::ReadOnly)) {
        QMessageBox::critical(this, "Błąd", "Nie można otworzyć pliku: " + filename);
        return false;
    }
    
    QByteArray jsonContent;
    if (!measurementjson::readArchiveJson(file, jsonContent)) {
        file.close();
        QMessageBox::warning(this, tr("Import sesji"),
            tr("Nie można odczytać zawartości pliku. Nie zmieniono bieżących danych."));
        return false;
    }
    file.close();

    MeasurementSession session = deserializeSessionFromJSON(jsonContent);
    if (session.sessionId.isEmpty()) {
        QMessageBox::warning(this, tr("Import sesji"),
            tr("Plik nie zawiera poprawnej struktury sesji pomiarowej. Nie zmieniono bieżących danych."));
        return false;
    }
    if (hasSessionContent() || session.patientId != m_patientId) {
        QMessageBox::warning(this, tr("Import sesji"),
            tr("Wybierz kartotekę zapisaną w pliku i zapisz oraz zresetuj bieżącą sesję przed importem."));
        return false;
    }
    m_patientSessions.append(session);
    m_sampleJournalPath.clear();
    m_activeSessionId.clear();
    m_sampleJournalFailed = false;
    m_completedSeriesStats = session.series;
    m_recordedSamples = session.samples;
    m_journalNextSequence.store(static_cast<quint64>(m_recordedSamples.size()) + 1,
                                std::memory_order_release);
    if (m_elasticConstantInput) {
        const QSignalBlocker blocker(m_elasticConstantInput);
        m_elasticConstantInput->setValue(session.elasticConstantNPerM);
    }
    if (m_patientMassInput) {
        const QSignalBlocker blocker(m_patientMassInput);
        m_patientMassInput->setValue(session.patientMassKg);
    }
    recalculateBiomechanicalResults();
    m_sessionElapsedOffsetSeconds = m_recordedSamples.isEmpty()
        ? 0.0 : m_recordedSamples.constLast().elapsedTimeSeconds;
    m_sessionStartTime = QDateTime::currentMSecsSinceEpoch() / 1000.0;
    m_sessionElapsedTimer.start();
    if (m_rawBox)
        m_rawBox->setTitle(tr("Surowe dane (ostatnie 100 z %1 próbek)").arg(m_recordedSamples.size()));
    showCurrentMeasurementData();
    updateUnitSelection();

    // Odśwież widok
    m_statsTable->setRowCount(0);
    for (const auto& series : m_completedSeriesStats) {
        for (const auto& rep : series.reps) {
            m_currentRepStats = rep;
            m_currentSeries = series.seriesNumber;
            m_currentRepInSeries = rep.repNumber;
            updateStatsTable();
        }
    }
    updateSeriesProgress();
    QMessageBox::information(this, "Sukces", "Sesja wczytana z: " + filename);
    return true;
}

void MeasurementTab::showCurrentMeasurementData()
{
    m_rawForceBuffer.clear();
    m_timeBuffer.clear();
    m_rawTable->setRowCount(0);
    m_rawTableLastSequence = 0;
    m_lastRawTableRefreshMs = -100;
    m_forcePlot->clearData();

    if (m_recordedSamples.isEmpty()) {
        if (m_rawBox)
            m_rawBox->setTitle(tr("Surowe dane (ostatnie 100 z 0 próbek)"));
        return;
    }

    // A session is normally locked to one acquisition mode. If an imported
    // legacy file contains mixed units, show only the final contiguous unit
    // segment rather than drawing ADC counts and newtons on one axis.
    constexpr int liveBufferCapacity = 10000;
    const QString displayUnit = m_recordedSamples.constLast().unit;
    const int displayStart = measurementview::visibleSuffixStart(
        m_recordedSamples, liveBufferCapacity);

    m_showRawValues = (displayUnit == "count");
    // Imported samples describe their own unit. Do not retain a stale RAW
    // selector for a calibrated archive, or a stale SI selector for RAW.
    if (m_showRawValues) m_currentUnit = ForceUnit::Raw;
    else if (m_currentUnit == ForceUnit::Raw) m_currentUnit = ForceUnit::Newtons;
    m_forcePlot->setUnit(m_currentUnit);
    updateUnitSelection();

    m_rawForceBuffer.reserve(m_recordedSamples.size() - displayStart);
    m_timeBuffer.reserve(m_recordedSamples.size() - displayStart);
    for (int i = displayStart; i < m_recordedSamples.size(); ++i) {
        const auto& sample = m_recordedSamples.at(i);
        m_rawForceBuffer.append(sample.value);
        m_timeBuffer.append(sample.elapsedTimeSeconds);
        m_forcePlot->addSample(sample.value, sample.elapsedTimeSeconds);
    }

    const int tableStart = std::max(displayStart, m_recordedSamples.size() - 100);
    for (int i = tableStart; i < m_recordedSamples.size(); ++i) {
        const auto& sample = m_recordedSamples.at(i);
        const int row = m_rawTable->rowCount();
        m_rawTable->insertRow(row);
        m_rawTable->setItem(row, 0, new QTableWidgetItem(
            QString::number(sample.elapsedTimeSeconds, 'f', 3)));
        const double displayed = m_showRawValues ? sample.value
            : (m_currentUnit == ForceUnit::Kilograms ? sample.value / 9.80665 : sample.value);
        m_rawTable->setItem(row, 1, new QTableWidgetItem(
            QString::number(displayed, 'f', 2)));
    }

    const double currentValue = m_recordedSamples.constLast().value;
    const double displayedValue = m_showRawValues ? currentValue
        : (m_currentUnit == ForceUnit::Kilograms ? currentValue / 9.80665 : currentValue);
    const QString unitLabel = m_showRawValues ? "ADC"
        : (m_currentUnit == ForceUnit::Kilograms ? "kgf" : "N");
    m_lblCurrentForce->setText(
        QString("Aktualny odczyt: %1 %2").arg(displayedValue, 0, 'f', 1).arg(unitLabel));
    m_forceBar->setValue(static_cast<int>(displayedValue));
    m_forceBar->setFormat(QString("%v %1").arg(unitLabel));
    m_rawBox->setTitle(tr("Surowe dane (ostatnie 100 z %1 próbek)").arg(m_recordedSamples.size()));
    m_rawTable->scrollToBottom();
    m_rawTableLastSequence = static_cast<quint64>(m_recordedSamples.size());
}

void MeasurementTab::loadPatientTrends()
{
    // Patient selection also refreshes this history. Empty states belong
    // inside the trends card, not in a modal dialog that interrupts selection.
    m_patientSessions.clear();
    if (!m_patientId.isEmpty()) loadAllHistoricalMeasurements();
    updateTrendsView();
}

void MeasurementTab::onShowTrends()
{
    bool showTrends = m_chkShowTrends->isChecked();
    m_trendsBox->setVisible(showTrends);
    
    if (showTrends) {
        loadPatientTrends();
    }
}

void MeasurementTab::updateTrendsView()
{
    if (!m_trendsContent) return;
    
    QLayout* layout = m_trendsContent->layout();
    if (!layout) return;
    QLayoutItem* item;
    while ((item = layout->takeAt(0)) != nullptr) {
        delete item->widget();
        delete item;
    }
    
    QString status;
    if (m_patientId.isEmpty())
        status = tr("Wybierz kartotekę pacjenta, aby wyświetlić trendy.");
    else if (m_patientSessions.isEmpty())
        status = tr("Brak zapisanych sesji pomiarowych dla tego pacjenta.");
    else
        status = tr("Wczytano sesji pomiarowych: %1. Pacjent: %2")
            .arg(m_patientSessions.size()).arg(m_patientId);
    QLabel* lblInfo = new QLabel(this);
    lblInfo->setTextFormat(Qt::PlainText);
    lblInfo->setText(status);
    lblInfo->setWordWrap(true);
    lblInfo->setObjectName(QStringLiteral("measurementTrendsStatus"));
    lblInfo->setFont(QFont("Arial", 8, QFont::Bold));
    layout->addWidget(lblInfo);
    if (m_patientSessions.isEmpty()) return;
    
    // Count rows once and avoid showing an empty plot for a session with no series.
    int seriesCount = 0;
    for (const auto& session : std::as_const(m_patientSessions))
        seriesCount += session.series.size();
    if (seriesCount == 0) {
        auto* empty = new QLabel(this);
        empty->setTextFormat(Qt::PlainText);
        empty->setText(tr("Zapisane sesje nie zawierają serii pomiarowych."));
        empty->setWordWrap(true);
        layout->addWidget(empty);
        return;
    }

    QTableWidget* trendsTable = new QTableWidget(this);
    trendsTable->setObjectName(QStringLiteral("measurementTrendsTable"));
    trendsTable->setAccessibleName(tr("Archiwalne serie pomiarowe"));
    trendsTable->setAccessibleDescription(tr("Tabela wyników archiwalnych, tylko do odczytu."));
    trendsTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    trendsTable->setColumnCount(6);
    trendsTable->setHorizontalHeaderLabels({
        "Data", "Seria", "Śr. Szczyt [N]", "Maks. Szczyt [N]", 
        "Wskaźnik Zmęczenia [%]", "Spójność [%]"
    });
    // Keep headings readable on narrow displays; the operator can resize columns.
    trendsTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
    trendsTable->horizontalHeader()->setResizeContentsPrecision(100);
    trendsTable->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    trendsTable->setAlternatingRowColors(true);
    
    // Populate both presentation surfaces from the same series traversal.
    trendsTable->setRowCount(seriesCount);

    QVector<double> dates;
    QVector<double> avgForces;
    QVector<double> maxForces;
    dates.reserve(seriesCount);
    avgForces.reserve(seriesCount);
    maxForces.reserve(seriesCount);
    int row = 0;
    for (const auto& session : std::as_const(m_patientSessions)) {
        for (const auto& series : session.series) {
            
            trendsTable->setItem(row, 0, new QTableWidgetItem(session.date));
            trendsTable->setItem(row, 1, new QTableWidgetItem(QString::number(series.seriesNumber)));
            trendsTable->setItem(row, 2, new QTableWidgetItem(QString::number(series.avgPeakForce, 'f', 1)));
            
            double maxPeak = 0;
            for (const auto& rep : series.reps) {
                if (rep.peakForce > maxPeak) maxPeak = rep.peakForce;
            }
            trendsTable->setItem(row, 3, new QTableWidgetItem(QString::number(maxPeak, 'f', 1)));
            trendsTable->setItem(row, 4, new QTableWidgetItem(QString::number(series.fatigueIndex, 'f', 1)));
            trendsTable->setItem(row, 5, new QTableWidgetItem(QString::number(series.consistencyScore, 'f', 1)));
            dates.append(row);
            avgForces.append(series.avgPeakForce);
            maxForces.append(maxPeak);
            ++row;
        }
    }
    
    // Limit initial content sizing work; avoid scanning every archived series.
    trendsTable->resizeColumnsToContents();
    layout->addWidget(trendsTable);
    
    QGroupBox* plotGroup = new QGroupBox("Wykres Trendów - Siła Szczytowa", this);
    QVBoxLayout* plotLayout = new QVBoxLayout();
    
    TrendsPlotWidget* trendsPlot = new TrendsPlotWidget(this);
    trendsPlot->setAccessibleName(tr("Wykres archiwalnej siły szczytowej"));
    trendsPlot->setAccessibleDescription(tr("Średnie i maksymalne wartości siły szczytowej według serii. Dane liczbowe znajdują się w tabeli."));
    trendsPlot->setMinimumHeight(250);
    
    trendsPlot->setData(dates, avgForces, maxForces);
    plotLayout->addWidget(trendsPlot);
    plotGroup->setLayout(plotLayout);
    layout->addWidget(plotGroup);
}

QByteArray MeasurementTab::serializeSessionToJSON(const MeasurementSession& session) const
{
    QJsonObject root;
    root["sessionId"] = session.sessionId;
    root["patientId"] = session.patientId;
    root["date"] = session.date;
    root["schemaVersion"] = 3;
    root["elasticConstantNPerM"] = session.elasticConstantNPerM;
    root["patientMassKg"] = session.patientMassKg;
    root["biomechanicalModel"] = QStringLiteral("hooke_linear_elastic_estimate");
    root["elasticStiffnessProvenance"] = QStringLiteral("operator_supplied_unverified");
    root["injuryRiskIndicatorInterpretation"] = QStringLiteral("unvalidated_force_time_heuristic");
    root["posturalStabilityInterpretation"] = QStringLiteral("requires_additional_sensor");
    root["biomechanicalMeanDefinitions"] = QJsonObject{
        {QStringLiteral("F_mean"), QStringLiteral("time_weighted_observed_intervals_or_sample_mean_fallback")},
        {QStringLiteral("F_set_mean"), QStringLiteral("arithmetic_mean_of_repetition_means")},
        {QStringLiteral("F_grand_mean"), QStringLiteral("repetition_count_weighted_set_means")}
    };

    QJsonArray samplesArray;
    for (const auto& sample : session.samples) {
        QJsonObject sampleObj;
        sampleObj["sequence"] = static_cast<qint64>(sample.sequence);
        sampleObj["timestampUnixMs"] = sample.timestampUnixMs;
        sampleObj["deviceTimestampMs"] = static_cast<qint64>(sample.deviceTimestampMs);
        sampleObj["elapsedTimeSeconds"] = sample.elapsedTimeSeconds;
        sampleObj["value"] = sample.value;
        sampleObj["rawValue"] = sample.rawValue;
        sampleObj["hasRawValue"] = sample.hasRawValue;
        sampleObj["calibratedMassKg"] = sample.calibratedMassKg;
        sampleObj["hasCalibratedMass"] = sample.hasCalibratedMass;
        sampleObj["unit"] = sample.unit;
        sampleObj["source"] = sample.source;
        sampleObj["quality"] = sample.quality;
        samplesArray.append(sampleObj);
    }
    root["samples"] = samplesArray;

    QJsonArray seriesArray;
    for (const auto& series : session.series) {
        QJsonObject seriesObj;
        seriesObj["seriesNumber"] = series.seriesNumber;
        seriesObj["avgPeakForce"] = series.avgPeakForce;
        seriesObj["medianPeakForce"] = series.medianPeakForce;
        seriesObj["fatigueIndex"] = series.fatigueIndex;
        seriesObj["totalWork"] = series.totalWork;
        seriesObj["avgRiseRate"] = series.avgRiseRate;
        seriesObj["avgFallRate"] = series.avgFallRate;
        seriesObj["seriesSpeed"] = series.seriesSpeed;
        seriesObj["consistencyScore"] = series.consistencyScore;
        seriesObj["impulseTotal"] = series.impulseTotal;
        QJsonArray seriesBiomechanicalValues;
        QJsonArray seriesBiomechanicalAvailability;
        const auto seriesValues = series.biomechanicalParams.values();
        for (std::size_t i = 0; i < BiomechanicalParams::ParameterCount; ++i) {
            seriesBiomechanicalValues.append(seriesValues[i]);
            seriesBiomechanicalAvailability.append(
                static_cast<int>(series.biomechanicalParams.availabilityAt(i)));
        }
        seriesObj["biomechanicalValues"] = seriesBiomechanicalValues;
        seriesObj["biomechanicalAvailability"] = seriesBiomechanicalAvailability;

        QJsonArray repsArray;
        for (const auto& rep : series.reps) {
            QJsonObject repObj;
            repObj["repNumber"] = rep.repNumber;
            repObj["peakForce"] = rep.peakForce;
            repObj["timeToPeak"] = rep.timeToPeak;
            repObj["riseRate"] = rep.riseRate;
            repObj["fallRate"] = rep.fallRate;
            repObj["duration"] = rep.duration;
            repObj["startTime"] = rep.startTime;
            repObj["endTime"] = rep.endTime;
            repObj["timeInTop8pct"] = rep.timeInTop8pct;
            repObj["timeInBottom8pct"] = rep.timeInBottom8pct;
            repObj["areaUnderCurve"] = rep.areaUnderCurve;
            repObj["avgForce"] = rep.avgForce;
            repObj["medianForce"] = rep.medianForce;
            repObj["modeForce"] = rep.modeForce;
            repObj["isValid"] = rep.isValid;
            QJsonArray repBiomechanicalValues;
            QJsonArray repBiomechanicalAvailability;
            const auto repValues = rep.biomechanicalParams.values();
            for (std::size_t i = 0; i < BiomechanicalParams::ParameterCount; ++i) {
                repBiomechanicalValues.append(repValues[i]);
                repBiomechanicalAvailability.append(
                    static_cast<int>(rep.biomechanicalParams.availabilityAt(i)));
            }
            repObj["biomechanicalValues"] = repBiomechanicalValues;
            repObj["biomechanicalAvailability"] = repBiomechanicalAvailability;

            QJsonObject biomechanicalInput;
            biomechanicalInput["repNumber"] = rep.biomechanicalData.repNumber;
            biomechanicalInput["startTime"] = static_cast<qint64>(rep.biomechanicalData.startTime);
            biomechanicalInput["peakTime"] = static_cast<qint64>(rep.biomechanicalData.peakTime);
            biomechanicalInput["endTime"] = static_cast<qint64>(rep.biomechanicalData.endTime);
            biomechanicalInput["startForce"] = rep.biomechanicalData.startForce;
            biomechanicalInput["peakForce"] = rep.biomechanicalData.peakForce;
            biomechanicalInput["endForce"] = rep.biomechanicalData.endForce;
            QJsonArray biomechanicalSamples;
            for (const auto& sample : rep.biomechanicalData.samples) {
                QJsonObject sampleObject;
                sampleObject["timestamp"] = static_cast<qint64>(sample.timestamp);
                sampleObject["force"] = sample.force;
                sampleObject["isValid"] = sample.isValid;
                biomechanicalSamples.append(sampleObject);
            }
            biomechanicalInput["samples"] = biomechanicalSamples;
            repObj["biomechanicalInput"] = biomechanicalInput;
            repsArray.append(repObj);
        }
        seriesObj["repetitions"] = repsArray;
        seriesArray.append(seriesObj);
    }
    root["series"] = seriesArray;
    
    QJsonDocument doc(root);
    return doc.toJson(QJsonDocument::Indented);
}

MeasurementSession MeasurementTab::deserializeSessionFromJSON(const QByteArray& json, bool includeSamples) const
{
    MeasurementSession session;
    
    const QJsonDocument doc = QJsonDocument::fromJson(json);
    if (doc.isNull()) return session;
    
    const QJsonObject root = doc.object();
    if (includeSamples && !measurementjson::validSession(root)) return session;
    session.sessionId = root["sessionId"].toString();
    session.patientId = root["patientId"].toString();
    session.date = root["date"].toString();
    session.elasticConstantNPerM = root["elasticConstantNPerM"].toDouble();
    session.patientMassKg = root["patientMassKg"].toDouble();

    if (includeSamples) {
        const QJsonArray samplesArray = root["samples"].toArray();
        session.samples.reserve(samplesArray.size());
        for (const auto& sampleValue : samplesArray) {
            const QJsonObject sampleObj = sampleValue.toObject();
            RecordedMeasurementSample sample;
            sample.sequence = static_cast<quint64>(sampleObj["sequence"].toVariant().toULongLong());
            sample.timestampUnixMs = sampleObj["timestampUnixMs"].toVariant().toLongLong();
            sample.deviceTimestampMs = static_cast<quint32>(sampleObj["deviceTimestampMs"].toVariant().toULongLong());
            sample.elapsedTimeSeconds = sampleObj["elapsedTimeSeconds"].toDouble();
            sample.value = sampleObj["value"].toDouble();
            sample.rawValue = sampleObj["rawValue"].toInt();
            sample.hasRawValue = sampleObj["hasRawValue"].toBool();
            sample.calibratedMassKg = sampleObj["calibratedMassKg"].toDouble();
            sample.hasCalibratedMass = sampleObj["hasCalibratedMass"].toBool();
            sample.unit = sampleObj["unit"].toString();
            sample.source = sampleObj["source"].toString();
            sample.quality = sampleObj["quality"].toString();
            session.samples.append(std::move(sample));
        }
    }

    const QJsonArray seriesArray = root["series"].toArray();
    session.series.reserve(seriesArray.size());
    for (const auto& seriesVal : seriesArray) {
        const QJsonObject seriesObj = seriesVal.toObject();
        SeriesStats series;
        series.seriesNumber = seriesObj["seriesNumber"].toInt();
        series.avgPeakForce = seriesObj["avgPeakForce"].toDouble();
        series.medianPeakForce = seriesObj["medianPeakForce"].toDouble();
        series.fatigueIndex = seriesObj["fatigueIndex"].toDouble();
        series.totalWork = seriesObj["totalWork"].toDouble();
        series.avgRiseRate = seriesObj["avgRiseRate"].toDouble();
        series.avgFallRate = seriesObj["avgFallRate"].toDouble();
        series.seriesSpeed = seriesObj["seriesSpeed"].toDouble();
        series.consistencyScore = seriesObj["consistencyScore"].toDouble();
        series.impulseTotal = seriesObj["impulseTotal"].toDouble();
        const QJsonArray seriesValuesJson = seriesObj["biomechanicalValues"].toArray();
        const QJsonArray seriesAvailabilityJson = seriesObj["biomechanicalAvailability"].toArray();
        std::array<double, BiomechanicalParams::ParameterCount> seriesValues{};
        for (int i = 0; i < static_cast<int>(BiomechanicalParams::ParameterCount) &&
                        i < seriesValuesJson.size(); ++i)
            seriesValues[static_cast<std::size_t>(i)] = seriesValuesJson[i].toDouble();
        series.biomechanicalParams.assignValues(seriesValues);
        for (int i = 0; i < static_cast<int>(BiomechanicalParams::ParameterCount) &&
                        i < seriesAvailabilityJson.size(); ++i) {
            const int status = seriesAvailabilityJson[i].toInt();
            if (status >= static_cast<int>(ParameterAvailability::InsufficientData) &&
                status <= static_cast<int>(ParameterAvailability::InvalidInput))
                series.biomechanicalParams.setAvailability(
                    static_cast<std::size_t>(i), static_cast<ParameterAvailability>(status));
        }

        const QJsonArray repsArray = seriesObj["repetitions"].toArray();
        series.reps.reserve(repsArray.size());
        for (const auto& repVal : repsArray) {
            const QJsonObject repObj = repVal.toObject();
            RepetitionStats rep;
            rep.repNumber = repObj["repNumber"].toInt();
            rep.peakForce = repObj["peakForce"].toDouble();
            rep.timeToPeak = repObj["timeToPeak"].toDouble();
            rep.riseRate = repObj["riseRate"].toDouble();
            rep.fallRate = repObj["fallRate"].toDouble();
            rep.duration = repObj["duration"].toDouble();
            rep.startTime = repObj["startTime"].toDouble();
            rep.endTime = repObj["endTime"].toDouble();
            rep.timeInTop8pct = repObj["timeInTop8pct"].toDouble();
            rep.timeInBottom8pct = repObj["timeInBottom8pct"].toDouble();
            rep.areaUnderCurve = repObj["areaUnderCurve"].toDouble();
            rep.avgForce = repObj["avgForce"].toDouble();
            rep.medianForce = repObj["medianForce"].toDouble();
            rep.modeForce = repObj["modeForce"].toDouble();
            rep.isValid = repObj["isValid"].toBool();
            const QJsonArray repValuesJson = repObj["biomechanicalValues"].toArray();
            const QJsonArray repAvailabilityJson = repObj["biomechanicalAvailability"].toArray();
            std::array<double, BiomechanicalParams::ParameterCount> repValues{};
            for (int i = 0; i < static_cast<int>(BiomechanicalParams::ParameterCount) &&
                            i < repValuesJson.size(); ++i)
                repValues[static_cast<std::size_t>(i)] = repValuesJson[i].toDouble();
            rep.biomechanicalParams.assignValues(repValues);
            for (int i = 0; i < static_cast<int>(BiomechanicalParams::ParameterCount) &&
                            i < repAvailabilityJson.size(); ++i) {
                const int status = repAvailabilityJson[i].toInt();
                if (status >= static_cast<int>(ParameterAvailability::InsufficientData) &&
                    status <= static_cast<int>(ParameterAvailability::InvalidInput))
                    rep.biomechanicalParams.setAvailability(
                        static_cast<std::size_t>(i), static_cast<ParameterAvailability>(status));
            }

            const QJsonObject biomechanicalInput = repObj["biomechanicalInput"].toObject();
            rep.biomechanicalData.repNumber = biomechanicalInput["repNumber"].toInt();
            rep.biomechanicalData.startTime = static_cast<std::uint32_t>(
                biomechanicalInput["startTime"].toVariant().toULongLong());
            rep.biomechanicalData.peakTime = static_cast<std::uint32_t>(
                biomechanicalInput["peakTime"].toVariant().toULongLong());
            rep.biomechanicalData.endTime = static_cast<std::uint32_t>(
                biomechanicalInput["endTime"].toVariant().toULongLong());
            rep.biomechanicalData.startForce = biomechanicalInput["startForce"].toDouble();
            rep.biomechanicalData.peakForce = biomechanicalInput["peakForce"].toDouble();
            rep.biomechanicalData.endForce = biomechanicalInput["endForce"].toDouble();
            if (includeSamples) {
                const QJsonArray biomechanicalSamples = biomechanicalInput["samples"].toArray();
                rep.biomechanicalData.samples.reserve(
                    static_cast<std::size_t>(biomechanicalSamples.size()));
                for (const auto& sampleValue : biomechanicalSamples) {
                    const QJsonObject sampleObject = sampleValue.toObject();
                    SensorSample sample(
                        static_cast<std::uint32_t>(sampleObject["timestamp"].toVariant().toULongLong()),
                        sampleObject["force"].toDouble());
                    sample.isValid = sampleObject["isValid"].toBool();
                    rep.biomechanicalData.samples.push_back(sample);
                }
            }
            series.reps.append(std::move(rep));
        }
        session.series.append(std::move(series));
    }
    
    return session;
}

// ============================================================================
// Metody SerialCommunication - implementacja
// ============================================================================

void MeasurementTab::setSerialConnection(std::shared_ptr<sensor::SerialCommunication> serial)
{
    ++m_serialBindingGeneration;
    if (m_serialPort && m_dataCallbackToken) {
        m_serialPort->removeDataCallback(m_dataCallbackToken);
        m_dataCallbackToken = 0;
    }
    m_measurementAdapter.reset();
    m_lastSensorData = sensor::SensorData();
    m_lastSensorArrivalNs = 0;
    m_lastManualCaptureArrivalNs = 0;
    m_hasPreviewTimestampOrigin = false;
    m_serialPort = serial;
    if (m_serialPort && m_measurementEngine) {
        m_measurementAdapter = std::make_unique<sensor::MeasurementSerialAdapter>(
            *m_serialPort, m_measurementEngine, "desktop-hx711", "count");
    }
    if (m_serialPort) {
        const auto bindingGeneration = m_serialBindingGeneration;
        m_dataCallbackToken = m_serialPort->addDataCallback([this, bindingGeneration](const sensor::SensorData& data) {
            const auto arrivalNs = monotonicNowNs();
            QMetaObject::invokeMethod(this, [this, data, arrivalNs, bindingGeneration]() {
                if (bindingGeneration != m_serialBindingGeneration) return;
                onSensorDataReceived(data, arrivalNs);
            }, Qt::QueuedConnection);
        });
    }
}

bool MeasurementTab::isArduinoConnected() const
{
    return m_serialPort && m_serialPort->isConnected();
}

void MeasurementTab::onSensorDataReceived(const sensor::SensorData& data, std::uint64_t arrivalNs)
{
    if (arrivalNs == 0 || arrivalNs < m_patientSensorAdmissionNs ||
        (m_lastSensorArrivalNs != 0 && arrivalNs <= m_lastSensorArrivalNs)) return;
    const bool fresh = freshSerialFrame(arrivalNs, monotonicNowNs());
    // Publish a second, calibrated SI stream for training and games. The
    // ordinary measurement engine deliberately retains raw ADC counts for
    // lossless acquisition and display; consumers must never interpret ADC
    // counts as physical force.
    if (m_trainingMeasurementEngine) {
        double forceNewtons = 0.0;
        const bool calibrated = data.isValid && fresh && rawToNewtons(data.value, forceNewtons);
        biofeedback::measurement::MeasurementInput input;
        input.deviceTimestampMs = data.timestamp;
        input.hasTimestamp = data.hasTimestamp;
        input.rawValue = data.value;
        input.value = calibrated ? forceNewtons : 0.0;
        input.unit = "N";
        input.source = "desktop-hx711-calibrated";
        input.sensorValid = calibrated;
        m_trainingMeasurementEngine->ingest(input);
    }

    // Always replace the last frame, including rejected frames, so manual
    // capture can never reuse a stale calibrated sample.
    m_lastSensorData = data;
    m_lastSensorArrivalNs = arrivalNs;
    if (!fresh) {
        m_lastSensorData.isValid = false;
        return;
    }
    if (!data.isValid || !data.hasTimestamp) {
        addDebugMessage(tr("Otrzymano nieprawidłową ramkę lub ramkę bez czasu urządzenia"), "WARNING");
        return;
    }
    // Desktop acquisition intentionally accepts valid RAW frames without firmware calibration.
    // Conversion is performed later by this GUI from the local calibration profile.
    // Per-frame logging at the sensor's sample rate floods the debug channel
    // and adds synchronous UI work to the acquisition hot path.

    if (!m_isMeasuring) {
        // Keep a live diagnostic preview available before the user starts a
        // recorded session. The shared acquisition engine continues to own
        // sample validation; this path only updates the presentation layer.
        double previewValue = static_cast<double>(data.value) * m_rawDisplayPolarity;
        ForceUnit previewUnit = ForceUnit::Raw;
        QString previewLabel = QStringLiteral("ADC");
        if (!m_showRawValues) {
            double calibratedForceN = 0.0;
            if (rawToNewtons(data.value, calibratedForceN)) {
                previewValue = calibratedForceN;
                previewUnit = m_currentUnit == ForceUnit::Kilograms
                    ? ForceUnit::Kilograms : ForceUnit::Newtons;
                if (previewUnit == ForceUnit::Kilograms) {
                    previewValue /= 9.80665;
                    previewLabel = QStringLiteral("kgf");
                } else {
                    previewLabel = QStringLiteral("N");
                }
            } else {
                previewLabel = QStringLiteral("ADC — brak kalibracji");
            }
        }

        if (!m_hasPreviewTimestampOrigin) {
            m_previewTimestampOriginMs = data.timestamp;
            m_hasPreviewTimestampOrigin = true;
        }
        const std::uint32_t elapsedMs = data.timestamp - m_previewTimestampOriginMs;
        if (m_forcePlot) {
            m_forcePlot->setUnit(previewUnit);
            m_forcePlot->addSample(previewValue,
                                   static_cast<double>(elapsedMs) / 1000.0);
        }
        if (m_lblCurrentForce) {
            m_lblCurrentForce->setText(
                QStringLiteral("Podgląd czujnika: %1 %2")
                    .arg(previewValue, 0, 'f', previewUnit == ForceUnit::Raw ? 0 : 2)
                    .arg(previewLabel));
        }
        if (m_forceBar) {
            m_forceBar->setValue(qBound(-100, static_cast<int>(previewValue), 100));
            m_forceBar->setFormat(QStringLiteral("%v %1").arg(previewLabel));
        }
        if (m_lblStatus) {
            m_lblStatus->setText(tr("Status: PODGLĄD NA ŻYWO — rejestracja nieaktywna"));
            m_lblStatus->setStyleSheet("color: #087f82; font-weight: bold;");
        }
        return;
    }

    // Both calibrated and RAW samples are committed by MeasurementEngine before
    // the GUI subscriber is notified; this callback only refreshes frame status.
}

void MeasurementTab::enqueueMeasurementSample(
    const biofeedback::measurement::MeasurementSample& sample)
{
    // The shared engine also feeds TrainingTab while this tab is idle. Do not
    // queue idle frames for this tab's inactive graph/repetition presentation.
    const quint64 sessionGeneration =
        m_measurementSessionGeneration.load(std::memory_order_acquire);
    if (!m_journalAdmission.load(std::memory_order_acquire) &&
        !m_sampleJournalFailed.load(std::memory_order_acquire))
        return;

    bool scheduleDrain = false;
    {
        std::lock_guard<std::mutex> lock(m_measurementQueueMutex);
        constexpr std::size_t MaximumQueuedSamples = 64;
        if (!m_measurementQueueAccepting ||
            sessionGeneration != m_measurementSessionGeneration.load(std::memory_order_acquire))
            return;
        // The durable journal already holds every acquired sample. This queue
        // is a low-latency analysis/UI buffer: on overload discard stale queued
        // frames, keep the newest frame, and reset the repetition detector in
        // the GUI drain rather than displaying seconds-old force values.
        if (m_measurementQueue.size() >= MaximumQueuedSamples) {
            const quint64 discarded = static_cast<quint64>(m_measurementQueue.size()) + 1;
            m_droppedMeasurementSamples += static_cast<std::size_t>(discarded);
            m_totalDroppedMeasurementSamples += discarded;
            m_measurementQueue.clear();
        }
        m_measurementQueue.push_back(sample);
        if (!m_measurementDrainScheduled) {
            m_measurementDrainScheduled = true;
            scheduleDrain = true;
        }
    }
    if (scheduleDrain) {
        const bool queued = QMetaObject::invokeMethod(this, [this]() {
            drainMeasurementSamples();
        }, Qt::QueuedConnection);
        if (!queued) {
            std::lock_guard<std::mutex> lock(m_measurementQueueMutex);
            m_droppedMeasurementSamples += m_measurementQueue.size();
            m_totalDroppedMeasurementSamples += m_measurementQueue.size();
            m_measurementQueue.clear();
            m_measurementDrainScheduled = false;
        }
    }
}

void MeasurementTab::drainMeasurementSamples()
{
    constexpr std::size_t MaximumBatch = 16;
    std::vector<biofeedback::measurement::MeasurementSample> batch;
    std::size_t dropped = 0;
    quint64 totalDropped = 0;
    bool scheduleAgain = false;
    {
        std::lock_guard<std::mutex> lock(m_measurementQueueMutex);
        dropped = std::exchange(m_droppedMeasurementSamples, 0);
        totalDropped = m_totalDroppedMeasurementSamples;
        const std::size_t count = std::min(MaximumBatch, m_measurementQueue.size());
        batch.reserve(count);
        for (std::size_t i = 0; i < count; ++i) {
            batch.push_back(std::move(m_measurementQueue.front()));
            m_measurementQueue.pop_front();
        }
        if (m_measurementQueue.empty()) {
            m_measurementDrainScheduled = false;
        } else {
            scheduleAgain = true;
        }
    }
    if (dropped != 0) {
        m_repetitionDetector.reset();
        addDebugMessage(QString("Przepełnienie kolejki pomiarowej: pominięto %1 próbek (łącznie %2); detektor powtórzeń zresetowany. Dziennik trwały zachowuje pełny strumień.")
                            .arg(static_cast<qulonglong>(dropped))
                            .arg(static_cast<qulonglong>(totalDropped)), "WARNING");
        if (m_lblStatus)
            m_lblStatus->setText(tr("Status: pominięto %1 klatek GUI; dziennik trwały zachowuje pełny pomiar")
                                     .arg(static_cast<qulonglong>(totalDropped)));
    }
    for (const auto& sample : batch)
        onMeasurementSample(sample);
    if (scheduleAgain) {
        const bool queued = QMetaObject::invokeMethod(this, [this]() {
            drainMeasurementSamples();
        }, Qt::QueuedConnection);
        if (!queued) {
            std::lock_guard<std::mutex> lock(m_measurementQueueMutex);
            m_droppedMeasurementSamples += m_measurementQueue.size();
            m_totalDroppedMeasurementSamples += m_measurementQueue.size();
            m_measurementQueue.clear();
            m_measurementDrainScheduled = false;
        }
    }
}

void MeasurementTab::onMeasurementSample(
    const biofeedback::measurement::MeasurementSample& sample)
{
    if (!m_isMeasuring) return;

    // Measure software queue age with the same monotonic clock used at engine
    // ingress. Wall-clock timestamps are deliberately excluded from latency.
    if (sample.ingestMonotonicNs != 0) {
        const auto nowNs = static_cast<std::uint64_t>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(
                std::chrono::steady_clock::now().time_since_epoch()).count());
        if (nowNs >= sample.ingestMonotonicNs) {
            m_uiDispatchLatencyWindowMs.append(
                static_cast<double>(nowNs - sample.ingestMonotonicNs) / 1.0e6);
            constexpr int MaximumLatencyWindow = 256;
            if (m_uiDispatchLatencyWindowMs.size() > MaximumLatencyWindow)
                m_uiDispatchLatencyWindowMs.remove(
                    0, m_uiDispatchLatencyWindowMs.size() - MaximumLatencyWindow);

            const qint64 elapsedMs = m_sessionElapsedTimer.elapsed();
            if (elapsedMs - m_lastDispatchLatencyReportMs >= 5000 &&
                !m_uiDispatchLatencyWindowMs.isEmpty()) {
                QVector<double> sorted = m_uiDispatchLatencyWindowMs;
                std::sort(sorted.begin(), sorted.end());
                const int count = sorted.size();
                const auto percentile = [&sorted, count](double fraction) {
                    const int index = std::min(
                        count - 1,
                        std::max(0, static_cast<int>(std::ceil(fraction * count)) - 1));
                    return sorted.at(index);
                };
                addDebugMessage(
                    QString("Opóźnienie ingest→GUI [ms]: p50=%1, p95=%2, p99=%3")
                        .arg(percentile(0.50), 0, 'f', 2)
                        .arg(percentile(0.95), 0, 'f', 2)
                        .arg(percentile(0.99), 0, 'f', 2),
                    "LATENCY");
                m_lastDispatchLatencyReportMs = elapsedMs;
            }
        }
    }

    if (!sample.isValid() || sample.unit != "count") {
        m_repetitionDetector.reset();
        return;
    }
    const std::int32_t raw = sample.rawValue;
    if (m_showRawValues) {
        readSingleSample(static_cast<double>(raw) * m_rawDisplayPolarity, sample.deviceTimestampMs,
                         raw, true, 0.0, false);
        return;
    }

    double forceNewtons = 0.0;
    if (!rawToNewtons(raw, forceNewtons)) {
        m_repetitionDetector.reset();
        return;
    }
    // A negative calibration scale is valid for a load cell whose ADC counts
    // decrease under tensile loading. The calibration sign corrects polarity.
    const double calibratedMassKg = forceNewtons / 9.80665;
    readSingleSample(forceNewtons, sample.deviceTimestampMs, raw, true,
                     calibratedMassKg, true);
}

// ============================================================================
// MeasurementTab - Konwersja jednostek i aktualizacja wyświetlania
// ============================================================================

double MeasurementTab::convertForce(double newtons, ForceUnit targetUnit) const
{
    switch (targetUnit) {
        case ForceUnit::Kilograms:
            // 1 kgf = 9.80665 N.
            return newtons / 9.80665;  // kilogram-siła (kgf)
        case ForceUnit::Raw:
            // Wartość surowa nie jest konwertowana z Newtonów
            return newtons;
        case ForceUnit::Newtons:
        default:
            return newtons;
    }
}

void MeasurementTab::updateCalibrationStatus()
{
    if (!m_calibrationStatusLabel) return;
    m_calibrationStatusLabel->setText(m_hasCalibrationProfile
        ? tr("Profil kalibracji: wczytany")
        : tr("Profil kalibracji: brak poprawnego profilu"));
}

void MeasurementTab::showCalibrationDetails()
{
    // This is a read-only snapshot of the last load. Do not reload a profile,
    // clear the training engine or change the unit in a presentation action.
    QMessageBox dialog(QMessageBox::Information, tr("Profil kalibracji"),
        m_hasCalibrationProfile
            ? tr("Ostatnio wczytany profil przeszedł walidację programu.")
            : tr("Brak poprawnego profilu kalibracji. Dostępny pozostaje tryb RAW."),
        QMessageBox::Ok, this);
    dialog.setTextFormat(Qt::PlainText);
    dialog.setInformativeText(tr("Wynik dotyczy ostatniego wczytania pliku, nie bieżącej zawartości dysku ani potwierdzenia zgodności z fizycznym czujnikiem. "
        "Nie jest potwierdzeniem dokładności pomiaru."));
    dialog.setDetailedText(tr("Plik: %1\nWynik: %2").arg(m_calibrationProfilePath,
        m_calibrationLoadError.isEmpty() ? tr("Brak błędu walidacji") : m_calibrationLoadError));
    dialog.exec();
}

bool MeasurementTab::loadCalibrationProfile(QString* error)
{
    QString loadError;
    const bool loaded = readCalibrationProfile(&loadError);
    m_calibrationLoadError = loadError;
    if (error) *error = loadError;
    updateCalibrationStatus();
    return loaded;
}

bool MeasurementTab::readCalibrationProfile(QString* error)
{
    const QString configPath = QDir(biofeedback::runtime::appConfigDirectory())
        .filePath(QStringLiteral("config.json"));
    QString profilePath = QDir(biofeedback::runtime::appConfigDirectory())
        .filePath(QStringLiteral("calibration/hx711.json"));

    QFile configFile(configPath);
    if (configFile.open(QIODevice::ReadOnly)) {
        QJsonParseError parseError;
        const QJsonDocument config = QJsonDocument::fromJson(configFile.readAll(), &parseError);
        if (parseError.error == QJsonParseError::NoError && config.isObject()) {
            const QJsonObject sensorConfig = config.object().value(QStringLiteral("sensor")).toObject();
            const int configuredPolarity = sensorConfig.value(QStringLiteral("raw_polarity")).toInt(-1);
            m_rawDisplayPolarity = configuredPolarity < 0 ? -1 : 1;
            const QString configuredPath = sensorConfig.value(QStringLiteral("calibration_profile")).toString();
            if (!configuredPath.trimmed().isEmpty()) {
                profilePath = configuredPath.startsWith(QLatin1Char('/'))
                    ? configuredPath
                    : QDir(biofeedback::runtime::appConfigDirectory()).filePath(configuredPath);
            }
        }
    }

    m_calibrationProfilePath = profilePath;
    QFile profileFile(profilePath);
    if (!profileFile.exists()) {
        // Provision a safe, explicit uncalibrated starter profile on first run.
        // A fabricated scale factor would silently produce false physical forces.
        const QFileInfo profileInfo(profilePath);
        QDir().mkpath(profileInfo.absolutePath());
        QJsonObject starterProfile{
            {QStringLiteral("schemaVersion"), 1},
            {QStringLiteral("deviceId"), QStringLiteral("UNASSIGNED-HX711")},
            {QStringLiteral("firmwareVersion"), QStringLiteral("")},
            {QStringLiteral("sensorModel"), QStringLiteral("HX711")},
            {QStringLiteral("unit"), QStringLiteral("g")},
            {QStringLiteral("zeroOffsetRaw"), 0.0},
            {QStringLiteral("scaleFactor"), 0.0},
            {QStringLiteral("referenceValue"), 0.0},
            {QStringLiteral("referenceRaw"), 0},
            {QStringLiteral("sampleCount"), 0},
            {QStringLiteral("createdAtUtc"), QStringLiteral("")},
            {QStringLiteral("status"), QStringLiteral("uncalibrated")}
        };
        QSaveFile starterFile(profilePath);
        if (starterFile.open(QIODevice::WriteOnly)) {
            starterFile.write(QJsonDocument(starterProfile).toJson(QJsonDocument::Indented));
            starterFile.commit();
        }
        m_hasCalibrationProfile = false;
        if (m_trainingMeasurementEngine) m_trainingMeasurementEngine->clearHistory();
        emit calibrationReadinessChanged(false);
        if (error) *error = tr("Utworzono domyślny plik profilu kalibracji (nie skalibrowano): %1. Wprowadź rzeczywiste wartości wzorcowe przed użyciem N/kg.")
                                .arg(profilePath);
        return false;
    }
    if (!profileFile.open(QIODevice::ReadOnly)) {
        m_hasCalibrationProfile = false;
        if (m_trainingMeasurementEngine) m_trainingMeasurementEngine->clearHistory();
        emit calibrationReadinessChanged(false);
        if (error) *error = tr("Nie można otworzyć pliku: %1").arg(profilePath);
        return false;
    }
    QJsonParseError profileParseError;
    const QJsonDocument profileJson = QJsonDocument::fromJson(profileFile.readAll(), &profileParseError);
    if (profileParseError.error != QJsonParseError::NoError || !profileJson.isObject()) {
        m_hasCalibrationProfile = false;
        if (m_trainingMeasurementEngine) m_trainingMeasurementEngine->clearHistory();
        emit calibrationReadinessChanged(false);
        if (error) *error = tr("Nieprawidłowy JSON profilu: %1").arg(profilePath);
        return false;
    }
    const QString deviceId = profileJson.object().value(QStringLiteral("deviceId")).toString();
    if (deviceId.isEmpty()) {
        m_hasCalibrationProfile = false;
        if (m_trainingMeasurementEngine) m_trainingMeasurementEngine->clearHistory();
        emit calibrationReadinessChanged(false);
        if (error) *error = tr("Profil nie zawiera deviceId.");
        return false;
    }

    std::string loadError;
    const auto profile = sensor::CalibrationProfileStore::load(
        profilePath.toStdString(), deviceId.toStdString(), &loadError);
    if (!profile) {
        m_hasCalibrationProfile = false;
        if (m_trainingMeasurementEngine) m_trainingMeasurementEngine->clearHistory();
        emit calibrationReadinessChanged(false);
        if (error) *error = QString::fromStdString(loadError);
        return false;
    }
    m_calibrationZeroOffsetRaw = profile->zeroOffsetRaw;
    m_calibrationScaleFactor = profile->scaleFactor;
    m_hasCalibrationProfile = true;
    if (m_trainingMeasurementEngine) m_trainingMeasurementEngine->clearHistory();
    emit calibrationReadinessChanged(true);
    if (error) error->clear();
    return true;
}

bool MeasurementTab::rawToNewtons(std::int32_t rawValue, double& forceNewtons) const
{
    if (!m_hasCalibrationProfile) return false;
    const auto grams = sensor::CalibrationMath::convertRawWithPolarity(
        rawValue, m_calibrationZeroOffsetRaw, m_calibrationScaleFactor,
        m_rawDisplayPolarity);
    if (!grams || !std::isfinite(*grams)) return false;
    forceNewtons = (*grams / 1000.0) * 9.80665;
    return std::isfinite(forceNewtons);
}

bool MeasurementTab::canChangeUnit() const
{
    const bool hasRepetitions = std::any_of(
        m_completedSeriesStats.cbegin(), m_completedSeriesStats.cend(),
        [](const SeriesStats& series) { return !series.reps.isEmpty(); });
    return !m_isMeasuring && m_recordedSamples.isEmpty() &&
        m_rawForceBuffer.isEmpty() && !hasRepetitions && m_sampleJournalPath.isEmpty();
}

void MeasurementTab::updateUnitSelection()
{
    if (!m_unitSelector) return;
    const QSignalBlocker blocker(m_unitSelector);
    const int index = m_unitSelector->findData(static_cast<int>(m_currentUnit));
    if (index >= 0) m_unitSelector->setCurrentIndex(index);
    const bool available = canChangeUnit();
    m_unitSelector->setEnabled(available);
    m_unitSelector->setToolTip(available
        ? tr("Wybierz jednostkę przed rozpoczęciem nowej sesji. N i kgf wymagają kalibracji.")
        : tr("Jednostka jest zablokowana do resetu bieżącej sesji. Zapisz wyniki przed resetem."));
    m_unitSelector->setAccessibleDescription(m_unitSelector->toolTip());
}

void MeasurementTab::setCurrentUnit(ForceUnit unit)
{
    if (!canChangeUnit()) {
        updateUnitSelection();
        return;
    }
    if (unit != ForceUnit::Raw && unit != ForceUnit::Newtons && unit != ForceUnit::Kilograms) {
        updateUnitSelection();
        return;
    }
    if (unit == m_currentUnit) {
        updateUnitSelection();
        return;
    }
    if (unit != ForceUnit::Raw) {
        QString error;
        if (!loadCalibrationProfile(&error)) {
            m_currentUnit = ForceUnit::Raw;
            m_showRawValues = true;
            if (m_forcePlot) m_forcePlot->setUnit(ForceUnit::Raw);
            updateUnitSelection();
            updateRawTableUnits();
            QMessageBox::information(this, tr("Brak profilu kalibracji"),
                tr("Dane RAW są nadal rejestrowane bez zmian. Aby wyświetlić N lub kgf, zapisz poprawny profil kalibracji w pliku calibration/hx711.json w katalogu konfiguracji aplikacji.\n\n%1").arg(error));
            return;
        }
    }

    m_currentUnit = unit;
    m_showRawValues = (unit == ForceUnit::Raw);
    // Only an empty session can change acquisition presentation. Never
    // rewrite already recorded samples or their calibration provenance.
    if (m_forcePlot) {
        m_forcePlot->clearData();
        m_forcePlot->setUnit(unit);
    }
    m_hasPreviewTimestampOrigin = false;
    if (m_lblCurrentForce) m_lblCurrentForce->setText(tr("Aktualny odczyt: —"));
    if (m_forceBar) {
        m_forceBar->setValue(0);
        m_forceBar->setFormat(QStringLiteral("—"));
    }
    updateUnitSelection();
    updateStatsTableUnits();
    updateRawTableUnits();
    updateRawTableBatch(true);
}

void MeasurementTab::updateUnitDisplay()
{
    QString unitLabel;
    if (m_showRawValues) {
        unitLabel = "ADC";
    } else {
        switch (m_currentUnit) {
            case ForceUnit::Kilograms: unitLabel = "kgf"; break;
            case ForceUnit::Raw: unitLabel = "ADC"; break;
            case ForceUnit::Newtons: default: unitLabel = "N"; break;
        }
    }

    // Aktualizuj etykietę aktualnej siły z nową jednostką
    if (m_lblCurrentForce && !m_rawForceBuffer.isEmpty()) {
        double currentForce = m_rawForceBuffer.last();
        double displayForce = currentForce;
        
        if (!m_showRawValues && m_currentUnit == ForceUnit::Kilograms) {
            displayForce = currentForce / 9.80665;
        }
        
        m_lblCurrentForce->setText(QString("Aktualny odczyt: %1 %2").arg(displayForce, 0, 'f', 1).arg(unitLabel));
    }
}

void MeasurementTab::updateStatsTableUnits()
{
    if (!m_statsTable) return;
    // Movement metrics are stored and reported in SI units. Changing the
    // live display unit must not relabel N values as kgf or ADC.
    if (m_statsTable->columnCount() == 12) {
        m_statsTable->setHorizontalHeaderLabels({
            "Seria", "Powt.", "Szczyt [N]", "Czas do szczytu [s]",
            "Rise Rate [N/s]", "Fall Rate [N/s]", "Top 8% [s]", "Bottom 8% [s]",
            "Impuls [N·s]", "Średnia [N]", "Mediana [N]", "Dominanta [N]"
        });
    }
}

void MeasurementTab::updateRawTableUnits()
{
    if (!m_rawTable) return;
    
    QString unitLabel;
    if (m_showRawValues) {
        unitLabel = "ADC";
    } else {
        switch (m_currentUnit) {
            case ForceUnit::Kilograms: unitLabel = "kgf"; break;
            case ForceUnit::Raw: unitLabel = "ADC"; break;
            case ForceUnit::Newtons: default: unitLabel = "N"; break;
        }
    }

    // Aktualizuj nagłówek kolumny siły
    if (m_rawTable->columnCount() > 1) {
        m_rawTable->setHorizontalHeaderItem(1, new QTableWidgetItem("Siła [" + unitLabel + "]"));
        const int rows = m_rawTable->rowCount();
        const int offset = std::max(0, m_rawForceBuffer.size() - rows);
        for (int row = 0; row < rows; ++row) {
            const int sampleIndex = offset + row;
            if (sampleIndex >= m_rawForceBuffer.size()) break;
            const double sample = m_rawForceBuffer[sampleIndex];
            const double displayed = m_showRawValues ? sample
                : (m_currentUnit == ForceUnit::Kilograms ? sample / 9.80665 : sample);
            m_rawTable->setItem(row, 1,
                new QTableWidgetItem(QString::number(displayed, 'f', 2)));
        }
    }
}


void MeasurementTab::addDebugMessage(const QString& message, const QString& type)
{
    // Wysyłaj wiadomość do centralnego DebugManager, który przekaże ją do DebugTab
    core::DebugManager::instance().sendDebugMessage(message, type);
}

} // namespace tab
