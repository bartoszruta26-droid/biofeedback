#include "gui/GraphWidget.hpp"
#include <QPainterPath>
#include <QFontMetrics>
#include <QLineF>
#include <iterator>
#include <utility>
#include <QGradient>
#include <QLinearGradient>
#include <QElapsedTimer>
#include <QHideEvent>
#include <cmath>
#include <iostream>
#include <sstream>

namespace gui {

GraphWidget::GraphWidget(QWidget *parent)
    : QWidget(parent)
    , m_yMin(0.0)
    , m_yMax(100.0)
    , m_autoScaleY(true)
    , m_timeRangeSeconds(60)
    , m_title(tr("Wykres Danych"))
    , m_yLabel(tr("Wartość"))
    , m_unit(tr("N"))
    , m_lineColor(QColor(0, 120, 215))
    , m_fillColor(QColor(0, 120, 215, 40))
    , m_gridColor(QColor(200, 200, 200))
    , m_textColor(QColor(50, 50, 50))
    , m_bgColor(QColor(255, 255, 255))
    , m_showGrid(true)
    , m_showValues(false)
    , m_showCurrent(true)
    , m_isPanning(false)
    , m_isHovering(false)
    , m_cacheValid(false)
    , m_renderCount(0)
    , m_errorCount(0)
    , m_invalidPointCount(0)
    , m_lastRenderTimeMs(0)
    , m_totalDataPointsAdded(0)
{
    setMinimumSize(400, 300);
    setMouseTracking(true);
    
    // Retention must work even when hidden, but an empty buffer needs no timer.
    m_pruneTimer = new QTimer(this);
    m_pruneTimer->setObjectName(QStringLiteral("graphPruneTimer"));
    m_pruneTimer->setInterval(50);
    connect(m_pruneTimer, &QTimer::timeout, this, &GraphWidget::pruneOldData);

    // Coalesce sample-driven paints without running a periodic idle repaint loop.
    m_presentationTimer = new QTimer(this);
    m_presentationTimer->setObjectName(QStringLiteral("graphPresentationTimer"));
    m_presentationTimer->setTimerType(Qt::PreciseTimer);
    m_presentationTimer->setSingleShot(true);
    m_presentationTimer->setInterval(16);
    connect(m_presentationTimer, &QTimer::timeout, this, QOverload<>::of(&QWidget::update));
    
    // Debug logging for initialization
    core::DebugManager::instance().sendDebugMessage(
        "GraphWidget initialized", 
        core::DebugLevel::DEBUG, 
        "GraphWidget::GraphWidget"
    );
}

GraphWidget::~GraphWidget()
{
}

void GraphWidget::addDataPoint(double value, const QDateTime& timestamp)
{
    try {
        // Validate input value - check for NaN or infinity
        if (std::isnan(value) || std::isinf(value)) {
            m_invalidPointCount++;
            core::DebugManager::instance().sendDebugMessage(
                QString("Invalid data point value (NaN/Inf): %1").arg(value),
                core::DebugLevel::WARNING,
                "GraphWidget::addDataPoint"
            );
            return;
        }
        
        // Presentation-only buffer: never allow a delayed GUI to grow without bound.
        constexpr int MaximumGraphPoints = 32000;
        if (!timestamp.isValid()) {
            ++m_invalidPointCount;
            return;
        }
        if (!m_dataPoints.isEmpty() &&
            timestamp < m_dataPoints.constLast().timestamp) {
            // Keep hover lookup correct even if a device clock is adjusted
            // or delayed samples arrive out of order.
            m_timestampsMonotonic = false;
        }
        m_dataPoints.append(DataPoint(timestamp, value));
        if (m_dataPoints.size() == 1) {
            m_cachedMin = m_cachedMax = value;
            m_extremaValid = true;
        } else if (m_extremaValid) {
            m_cachedMin = std::min(m_cachedMin, value);
            m_cachedMax = std::max(m_cachedMax, value);
        }
        ++m_dataRevision;
        if (!m_pruneTimer->isActive()) m_pruneTimer->start();
        if (m_dataPoints.size() > MaximumGraphPoints) {
            const int evicted = m_dataPoints.size() - MaximumGraphPoints;
            if (m_isHovering) {
                for (int i = 0; i < evicted; ++i) {
                    const auto& point = m_dataPoints.at(i);
                    if (point.timestamp == m_hoveredPoint.timestamp && point.value == m_hoveredPoint.value) {
                        m_isHovering = false;
                        m_hoveredPoint = DataPoint{};
                        break;
                    }
                }
            }
            for (int i = 0; i < evicted && m_extremaValid; ++i)
                invalidateRemovedExtremum(m_dataPoints.at(i).value);
            m_dataPoints.remove(0, evicted);
        }
        m_totalDataPointsAdded++;

        // Initialize the axis from the first sample, then amortize subsequent
        // full-buffer autoscaling to about 10 calculations/s at 80 SPS.
        if (m_autoScaleY && (m_dataPoints.size() == 1 || ++m_samplesSinceAutoScale >= 8)) {
            calculateAutoScale();
            m_samplesSinceAutoScale = 0;
        }
        
        m_cacheValid = false;
        if (isVisible() && !m_presentationTimer->isActive())
            m_presentationTimer->start();
    } catch (const std::exception& e) {
        m_errorCount++;
        core::DebugManager::instance().sendDebugMessage(
            QString("Exception in addDataPoint: %1").arg(e.what()),
            core::DebugLevel::ERROR,
            "GraphWidget::addDataPoint"
        );
    } catch (...) {
        m_errorCount++;
        core::DebugManager::instance().sendDebugMessage(
            "Unknown exception in addDataPoint",
            core::DebugLevel::ERROR,
            "GraphWidget::addDataPoint"
        );
    }
}

void GraphWidget::clear()
{
    m_presentationTimer->stop();
    m_pruneTimer->stop();
    if (!m_dataPoints.isEmpty()) ++m_dataRevision;
    m_dataPoints.clear();
    m_extremaValid = false;
    // Never carry a highlighted sample or drag interaction into a new dataset.
    m_isHovering = false;
    m_hoveredPoint = DataPoint{};
    m_isPanning = false;
    unsetCursor();
    m_samplesSinceAutoScale = 0;
    m_timestampsMonotonic = true;
    if (m_autoScaleY) {
        m_yMin = 0.0;
        m_yMax = 100.0;
    }
    m_cacheValid = false;
    update();
}

void GraphWidget::setTimeRange(int seconds)
{
    if (seconds > 0 && seconds != m_timeRangeSeconds) {
        m_timeRangeSeconds = seconds;
        pruneOldData();
        m_cacheValid = false;
        update();
    }
}

void GraphWidget::setYRange(double min, double max, bool autoScale)
{
    if (!autoScale && (!std::isfinite(min) || !std::isfinite(max) ||
                       min >= max || !std::isfinite(max - min)))
        return;

    // Reapplying an unchanged manual range does not invalidate the cache.
    if (!autoScale && !m_autoScaleY && m_yMin == min && m_yMax == max) return;
    const bool wasAutoScaling = m_autoScaleY;
    const double previousMin = m_yMin;
    const double previousMax = m_yMax;
    m_autoScaleY = autoScale;
    if (autoScale) {
        calculateAutoScale();
        m_samplesSinceAutoScale = 0;
        // Refresh the scale calculation and cadence even on a visual no-op.
        if (wasAutoScaling && m_yMin == previousMin && m_yMax == previousMax) return;
    } else {
        m_yMin = min;
        m_yMax = max;
    }
    m_cacheValid = false;
    update();
}

void GraphWidget::setTitle(const QString& title)
{
    if (m_title == title) return;
    m_title = title;
    update();
}

void GraphWidget::setYLabel(const QString& label)
{
    if (m_yLabel == label) return;
    m_yLabel = label;
    update();
}

void GraphWidget::setUnit(const QString& unit)
{
    if (m_unit == unit) return;
    m_unit = unit;
    update();
}

void GraphWidget::setLineColor(const QColor& color)
{
    if (m_lineColor == color) return;
    m_lineColor = color;
    update();
}

void GraphWidget::setFillColor(const QColor& color)
{
    if (m_fillColor == color) return;
    m_fillColor = color;
    update();
}

void GraphWidget::setShowGrid(bool enabled)
{
    if (m_showGrid == enabled) return;
    m_showGrid = enabled;
    update();
}

void GraphWidget::setShowValues(bool enabled)
{
    if (m_showValues == enabled) return;
    m_showValues = enabled;
    update();
}

void GraphWidget::refresh()
{
    update();
}

void GraphWidget::pruneOldData()
{
    if (m_dataPoints.isEmpty()) {
        m_pruneTimer->stop();
        return;
    }

    const QDateTime cutoff = QDateTime::currentDateTime().addSecs(-m_timeRangeSeconds);
    int removeCount = 0;

    if (m_timestampsMonotonic) {
        // Fast path: monotonic acquisition timestamps form an expired prefix.
        while (removeCount < m_dataPoints.size() &&
               m_dataPoints.at(removeCount).timestamp < cutoff) {
            invalidateRemovedExtremum(m_dataPoints.at(removeCount).value);
            ++removeCount;
            if (removeCount >= 32 && !m_extremaValid) {
                // With extrema already invalid, only the end of the expired prefix matters.
                const auto firstKept = std::lower_bound(
                    m_dataPoints.cbegin() + removeCount, m_dataPoints.cend(), cutoff,
                    [](const DataPoint& point, const QDateTime& time) {
                        return point.timestamp < time;
                    });
                removeCount = static_cast<int>(std::distance(m_dataPoints.cbegin(), firstKept));
                break;
            }
        }
        if (removeCount > 0) {
            m_dataPoints.remove(0, removeCount);
        }
    } else {
        // Clock adjustments or delayed samples can put expired points anywhere.
        const auto expired = [&cutoff](const DataPoint& point) {
            return point.timestamp < cutoff;
        };
        // Non-const iterators detach a shared QVector even if nothing expires.
        // Find an expired point using const iterators before requesting writes.
        const auto firstExpired = std::find_if(
            m_dataPoints.cbegin(), m_dataPoints.cend(), expired);
        if (firstExpired == m_dataPoints.cend()) return;
        const auto firstIndex = std::distance(m_dataPoints.cbegin(), firstExpired);
        const auto newEnd = std::remove_if(
            m_dataPoints.begin() + firstIndex, m_dataPoints.end(), expired);
        removeCount = static_cast<int>(std::distance(newEnd, m_dataPoints.end()));
        if (removeCount > 0) {
            m_dataPoints.erase(newEnd, m_dataPoints.end());
            // Out-of-order expiry can remove arbitrary positions.
            m_extremaValid = false;
        }
    }

    // A buffer with zero or one point is necessarily chronological.
    // Resume the ordered fast path after old out-of-order data expires.
    if (m_dataPoints.size() <= 1) m_timestampsMonotonic = true;
    if (m_dataPoints.isEmpty()) {
        m_pruneTimer->stop();
        m_extremaValid = false;
    }
    if (removeCount > 0) {
        ++m_dataRevision;
        if (m_isHovering && m_hoveredPoint.timestamp < cutoff) {
            m_isHovering = false;
            m_hoveredPoint = DataPoint{};
        }
        if (m_autoScaleY) {
            calculateAutoScale();
            m_samplesSinceAutoScale = 0;
        }
        m_cacheValid = false;
        update();
    }
}

void GraphWidget::invalidateRemovedExtremum(double value)
{
    if (m_extremaValid && (value == m_cachedMin || value == m_cachedMax))
        m_extremaValid = false;
}

void GraphWidget::calculateAutoScale()
{
    try {
        if (m_dataPoints.isEmpty()) {
            m_yMin = 0.0;
            m_yMax = 100.0;
            return;
        }
        
        // Appends maintain exact extrema; rebuild only when an extremum
        // may have been removed. Keep the existing axis update cadence.
        if (!m_extremaValid) {
            m_cachedMin = std::numeric_limits<double>::max();
            m_cachedMax = std::numeric_limits<double>::lowest();
            for (const DataPoint& point : std::as_const(m_dataPoints)) {
                if (!std::isfinite(point.value)) continue;
                m_cachedMin = std::min(m_cachedMin, point.value);
                m_cachedMax = std::max(m_cachedMax, point.value);
            }
            m_extremaValid = true;
        }
        const double minVal = m_cachedMin;
        const double maxVal = m_cachedMax;
        
        // Dodaj margines 10%
        double range = maxVal - minVal;
        if (range < 0.001) range = 100.0;  // Minimalny zakres
        
        m_yMin = minVal - range * 0.1;
        m_yMax = maxVal + range * 0.1;
        
        // Dla wartości raw (bardzo dużych) lub ujemnych - nie ograniczaj do zera
        // Pozwól na wyświetlanie wartości ujemnych dla tensometrów
    } catch (const std::exception& e) {

        // Set safe defaults on error
        m_yMin = 0.0;
        m_yMax = 100.0;
    } catch (...) {

        m_yMin = 0.0;
        m_yMax = 100.0;
    }
}

void GraphWidget::paintEvent(QPaintEvent *event)
{
    try {

        Q_UNUSED(event);
        // One time reference for the entire frame prevents horizontal jitter
        // and avoids repeated system-clock queries for every plotted sample.
        m_renderNow = QDateTime::currentDateTime();

        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        
        // Tło
        painter.fillRect(rect(), m_bgColor);
        
        if (m_dataPoints.isEmpty()) {
            // Keep the quantity and unit visible without drawing numeric ticks.
            drawLabels(painter);
            painter.setPen(m_textColor);
            painter.setFont(QFont("Arial", 8));
            painter.drawText(plotArea(), Qt::AlignCenter, tr("Brak danych"));
            return;
        }

        try {
            drawGrid(painter);

        } catch (const std::exception& e) {

        }
        
        try {
            drawAxes(painter);

        } catch (const std::exception& e) {

        }
        
        try {
            drawDataLine(painter);

        } catch (const std::exception& e) {

        }
        
        // The last marker and its label use the same position in this frame.
        const QPointF lastPoint = dataToScreen(m_dataPoints.constLast());
        try {
            drawDataPoints(painter, lastPoint);

        } catch (const std::exception& e) {

        }
        
        try {
            drawLabels(painter);

        } catch (const std::exception& e) {

        }
        
        if (m_showCurrent && !m_dataPoints.isEmpty()) {
            try {
                drawCurrentValue(painter, lastPoint);

            } catch (const std::exception& e) {

            }
        }

    } catch (const std::exception& e) {

    } catch (...) {

    }
}

void GraphWidget::hideEvent(QHideEvent *event)
{
    m_presentationTimer->stop();
    QWidget::hideEvent(event);
}

void GraphWidget::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    m_cacheValid = false;
}

void GraphWidget::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        m_isPanning = true;
        m_lastMousePos = event->pos();
        setCursor(Qt::ClosedHandCursor);
    }
}

void GraphWidget::mouseMoveEvent(QMouseEvent *event)
{
    const bool wasHovering = m_isHovering;
    if (m_isPanning) {
        // Implementacja przesuwania wykresu
        m_lastMousePos = event->pos();
    }
    
    // Use one consistent time reference for hit-testing this mouse event.
    m_renderNow = QDateTime::currentDateTime();

    // Detekcja najechania na punkt danych
    QPointF dataPos = screenToData(event->pos());
    m_isHovering = false;
    
    // Fast binary-search path is used only while timestamps are monotonic.
    // If the device clock changes or delayed frames arrive out of order,
    // fall back to a correct bounded-buffer scan rather than mis-hitting.
    const QRectF area = plotArea();
    if (area.width() > 0.0 && !m_dataPoints.isEmpty()) {
        constexpr double hoverRadius = 5.0;
        const qint64 centerMs = static_cast<qint64>(dataPos.x());
        const qint64 radiusMs = qMax<qint64>(
            1, static_cast<qint64>(
                (hoverRadius * m_timeRangeSeconds * 1000.0) / area.width()));

        const QPointF cursorPos(event->pos());
        auto testPoint = [&](const DataPoint& point) {
            const QPointF screenPos = dataToScreen(point);
            // Reject outside the bounding square before measuring radial distance.
            if (std::abs(screenPos.x() - cursorPos.x()) >= hoverRadius ||
                std::abs(screenPos.y() - cursorPos.y()) >= hoverRadius)
                return false;
            if (QLineF(screenPos, cursorPos).length() < hoverRadius) {
                m_isHovering = true;
                m_hoveredPoint = point;
                emit hovered(point, dataPos);
                return true;
            }
            return false;
        };

        if (m_timestampsMonotonic) {
            const auto first = std::lower_bound(
                m_dataPoints.cbegin(), m_dataPoints.cend(), centerMs - radiusMs,
                [](const DataPoint& point, qint64 timestampMs) {
                    return point.timestamp.toMSecsSinceEpoch() < timestampMs;
                });
            const auto last = std::upper_bound(
                first, m_dataPoints.cend(), centerMs + radiusMs,
                [](qint64 timestampMs, const DataPoint& point) {
                    return timestampMs < point.timestamp.toMSecsSinceEpoch();
                });
            for (auto it = first; it != last; ++it) {
                if (testPoint(*it)) break;
            }
        } else {
            for (const DataPoint& point : std::as_const(m_dataPoints)) {
                if (testPoint(point)) break;
            }
        }
    }    
    // Hover transitions and active interactions still repaint even while
    // acquisition is idle. A pointer miss with no marker changes no overlay.
    if (wasHovering || m_isHovering || m_isPanning) update();
}

void GraphWidget::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        m_isPanning = false;
        setCursor(Qt::ArrowCursor);
    }
}

void GraphWidget::wheelEvent(QWheelEvent *event)
{
    const int delta = event->angleDelta().y();
    if (!m_wheelTimeRangeEnabled || delta == 0) {
        event->ignore();
        return;
    }
    // Keep an explicit programmatic range intact when a wheel step cannot
    // move in the requested direction. Avoid pruning on unchanged ranges.
    if ((delta > 0 && m_timeRangeSeconds <= 5) ||
        (delta < 0 && m_timeRangeSeconds >= 300)) {
        event->ignore();
        return;
    }
    const int nextRange = delta > 0 ? qMax(5, m_timeRangeSeconds - 5)
                                   : qMin(300, m_timeRangeSeconds + 5);
    setTimeRange(nextRange);
    emit yRangeChanged(m_yMin, m_yMax);
    event->accept();
}

void GraphWidget::leaveEvent(QEvent *event)
{
    Q_UNUSED(event);
    if (!m_isHovering) return;
    m_isHovering = false;
    update();
}

void GraphWidget::drawGrid(QPainter& painter)
{
    if (!m_showGrid) {
        return;
    }

    const QRectF area = plotArea();
    // Cache geometry only; the pen still follows the current theme.
    if (!m_gridArea || *m_gridArea != area) {
        const int left = static_cast<int>(area.left());
        const int top = static_cast<int>(area.top());
        const int right = static_cast<int>(area.right());
        const int bottom = static_cast<int>(area.bottom());

        for (int i = 0; i <= gridRows; ++i) {
            const int y = static_cast<int>(area.top() + area.height() * i / gridRows);
            m_gridLines[i] = QLine(left, y, right, y);
        }
        for (int i = 0; i <= gridColumns; ++i) {
            const int x = static_cast<int>(area.left() + area.width() * i / gridColumns);
            m_gridLines[gridRows + 1 + i] = QLine(x, top, x, bottom);
        }
        m_gridArea = area;
    }

    painter.setPen(QPen(m_gridColor, 1, Qt::DashLine));
    painter.drawLines(m_gridLines, static_cast<int>(std::size(m_gridLines)));
}

void GraphWidget::drawAxes(QPainter& painter)
{
    try {

        QRectF area = plotArea();
        
        painter.setPen(QPen(m_textColor, 2));
        
        // Oś X
        painter.drawLine(static_cast<int>(area.left()), static_cast<int>(area.bottom()),
                        static_cast<int>(area.right()), static_cast<int>(area.bottom()));

        // Oś Y
        painter.drawLine(static_cast<int>(area.left()), static_cast<int>(area.top()),
                        static_cast<int>(area.left()), static_cast<int>(area.bottom()));


    } catch (const std::exception& e) {

        throw;
    } catch (...) {

        throw;
    }
}

namespace {
QPointF projectGraphPoint(const QDateTime& timestamp, double value, const QRectF& area,
                         qint64 msNow, qint64 msRange, double yMin, double yMax, double yRange)
{
    const qint64 msPoint = timestamp.toMSecsSinceEpoch();
    double xRatio = static_cast<double>(msPoint - (msNow - msRange)) / msRange;
    xRatio = qBound(0.0, xRatio, 1.0);

    // Respect every valid fixed range. Clamp before subtraction to
    // avoid overflow from finite samples far outside the viewport.
    const double boundedValue = qBound(yMin, value, yMax);
    const double yRatio = qBound(0.0, (boundedValue - yMin) / yRange, 1.0);

    double x = area.left() + xRatio * area.width();
    double y = area.bottom() - yRatio * area.height();

    // Validate result
    if (std::isnan(x) || std::isnan(y) || std::isinf(x) || std::isinf(y)) {

        return QPointF(0, 0);
    }

    return QPointF(x, y);
}
} // namespace

void GraphWidget::drawDataLine(QPainter& painter)
{
    if (m_dataPoints.size() < 2) {
        return;
    }

    const QRectF area = plotArea();
    const int bucketCount = qMax(1, static_cast<int>(std::ceil(area.width())));
    struct PixelBucket {
        // Sample indices are nonnegative; -1 marks an empty column.
        int minIndex{-1};
        int maxIndex{0};
        QPointF minPoint;
        QPointF maxPoint;
    };

    // Min/max envelope: at most two vertices per horizontal pixel column.
    // This preserves narrow peaks while avoiding thousands of off-screen
    // painter path segments when the sample rate exceeds display resolution.
    QVector<PixelBucket> buckets(bucketCount);
    // All points in this paint use the same area, time anchor and window.
    const QDateTime now = m_renderNow.isValid() ? m_renderNow : QDateTime::currentDateTime();
    const qint64 msNow = now.toMSecsSinceEpoch();
    const qint64 msRange = static_cast<qint64>(m_timeRangeSeconds) * 1000;
    const double yRange = m_yMax - m_yMin;
    const bool projectable = area.width() > 0 && area.height() > 0 && msRange > 0 &&
                             std::isfinite(yRange) && yRange > 0.0;
    for (int i = 0; i < m_dataPoints.size(); ++i) {
        const DataPoint& sample = m_dataPoints.at(i);
        const QPointF point = projectable ? projectGraphPoint(sample.timestamp, sample.value, area,
                                               msNow, msRange, m_yMin, m_yMax, yRange) : QPointF(0, 0);
        if (!std::isfinite(point.x()) || !std::isfinite(point.y())) {
            continue;
        }

        const int column = qBound(
            0, static_cast<int>(point.x() - area.left()), bucketCount - 1);
        PixelBucket& bucket = buckets[column];
        if (bucket.minIndex < 0) {
            bucket.minIndex = bucket.maxIndex = i;
            bucket.minPoint = bucket.maxPoint = point;
            continue;
        }
        if (point.y() < bucket.minPoint.y()) {
            bucket.minPoint = point;
            bucket.minIndex = i;
        }
        if (point.y() > bucket.maxPoint.y()) {
            bucket.maxPoint = point;
            bucket.maxIndex = i;
        }
    }

    QPainterPath path;
    bool started = false;
    for (const PixelBucket& bucket : buckets) {
        if (bucket.minIndex < 0) {
            continue;
        }
        const bool minFirst = bucket.minIndex <= bucket.maxIndex;
        const QPointF first = minFirst ? bucket.minPoint : bucket.maxPoint;
        const QPointF second = minFirst ? bucket.maxPoint : bucket.minPoint;
        if (!started) {
            path.moveTo(first);
            started = true;
        } else {
            path.lineTo(first);
        }
        if (bucket.minIndex != bucket.maxIndex) {
            path.lineTo(second);
        }
    }

    if (!started) {
        return;
    }

    painter.setPen(QPen(m_lineColor, 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.drawPath(path);

    // The stroke is already painted; reuse its path for the fill.
    path.lineTo(area.right(), area.bottom());
    path.lineTo(area.left(), area.bottom());
    path.closeSubpath();

    painter.setBrush(m_fillColor);
    painter.setPen(Qt::NoPen);
    painter.drawPath(path);
}

void GraphWidget::drawDataPoints(QPainter& painter, const QPointF& lastPoint)
{
    try {

        if (m_dataPoints.isEmpty()) {

            return;
        }
        
        painter.setBrush(m_lineColor);
        painter.setPen(Qt::NoPen);
        
        // Rysuj tylko ostatni punkt lub punkty w pobliżu kursora
        if (!m_dataPoints.isEmpty()) {
            // Validate point coordinates
            if (std::isnan(lastPoint.x()) || std::isnan(lastPoint.y()) ||
                std::isinf(lastPoint.x()) || std::isinf(lastPoint.y())) {

            } else {

                painter.drawEllipse(lastPoint, 4, 4);
            }
        }
        
        // Podświetl punkt pod kursorem
        if (m_isHovering) {
            QPointF hoverPoint = dataToScreen(m_hoveredPoint);
            
            if (std::isnan(hoverPoint.x()) || std::isnan(hoverPoint.y()) ||
                std::isinf(hoverPoint.x()) || std::isinf(hoverPoint.y())) {

            } else {

                painter.setBrush(QColor(255, 100, 100));
                painter.drawEllipse(hoverPoint, 6, 6);
            }
        }

    } catch (const std::exception& e) {

        throw;
    } catch (...) {

        throw;
    }
}

void GraphWidget::drawLabels(QPainter& painter)
{
    try {

        QRectF area = plotArea();
        
        painter.setPen(m_textColor);
        const QFont axisFont("Arial", 7);
        painter.setFont(axisFont);
        
        // Tytuł
        if (!m_title.isEmpty()) {

            QFont titleFont = painter.font();
            titleFont.setBold(true);
            titleFont.setPointSize(8);
            painter.setFont(titleFont);
            const QString title = painter.fontMetrics().elidedText(m_title, Qt::ElideRight,
                qMax(0, static_cast<int>(area.width())));
            painter.drawText(QRectF(area.left(), 2.0, area.width(), 18.0),
                Qt::AlignLeft | Qt::AlignVCenter, title);
            painter.setFont(axisFont);
        }
        
        // Etykieta osi Y
        if (!m_yLabel.isEmpty()) {

            const QString axisLabel = m_unit.isEmpty() ? m_yLabel
                : m_yLabel + QStringLiteral(" [") + m_unit + QStringLiteral("]");
            painter.drawText(QRectF(area.left(), 20.0, area.width(), 16.0),
                Qt::AlignLeft | Qt::AlignVCenter,
                painter.fontMetrics().elidedText(axisLabel, Qt::ElideRight,
                    qMax(0, static_cast<int>(area.width()))));
        }
        
        // An empty buffer must not imply any measured values or time ticks.
        if (m_dataPoints.isEmpty()) return;

        // Wartości na osi Y

        constexpr int gridLines = 5;
        if (m_yAxisTickMin != m_yMin || m_yAxisTickMax != m_yMax ||
            std::signbit(m_yAxisTickMin) != std::signbit(m_yMin) ||
            std::signbit(m_yAxisTickMax) != std::signbit(m_yMax)) {
            const double span = m_yMax - m_yMin;
            for (int i = 0; i <= gridLines; ++i) {
                const double value = m_yMax - span * (static_cast<double>(i) / gridLines);
                m_yAxisTickLabels[i] = !std::isfinite(value) ? QString()
                    : (span < 1.0 || std::abs(value) >= 1e9)
                        ? QString::number(value, 'g', 17) : QString::number(value, 'f', 1);
            }
            m_yAxisTickMin = m_yMin;
            m_yAxisTickMax = m_yMax;
        }
        for (int i = 0; i <= gridLines; ++i) {
            const QString& label = m_yAxisTickLabels[i];
            if (label.isNull()) continue;
            const int y = static_cast<int>(area.top() + area.height() * i / gridLines);
            painter.drawText(5, y + 3, label);
        }

        // Wartości na osi X (czas)

        int timeSteps = 6;
        const QDateTime now = m_renderNow;
        const double labelWidth = painter.fontMetrics().horizontalAdvance(QStringLiteral("00:00:00")) + 8.0;
        if (width() < labelWidth || area.width() <= 0.0) return;
        const double lastLeft = qBound(0.0, area.right() - labelWidth / 2.0, width() - labelWidth);
        double previousRight = -4.0;
        for (int i = 0; i <= timeSteps; ++i) {
            const double x = area.left() + area.width() * i / timeSteps;
            const double labelLeft = qBound(0.0, x - labelWidth / 2.0, width() - labelWidth);
            if (labelLeft < previousRight + 4.0 ||
                (i < timeSteps && i > 0 && labelLeft + labelWidth + 4.0 > lastLeft))
                continue;
            const qint64 seconds = -static_cast<qint64>(m_timeRangeSeconds) * (timeSteps - i) / timeSteps;
            const QString label = now.addSecs(seconds).time().toString("hh:mm:ss");
            painter.drawText(QRectF(labelLeft, area.bottom() + 8.0, labelWidth, 20.0),
                Qt::AlignCenter, label);
            previousRight = labelLeft + labelWidth;
        }

    } catch (const std::exception& e) {

        throw;
    } catch (...) {

        throw;
    }
}

void GraphWidget::drawCurrentValue(QPainter& painter, const QPointF& pos)
{
    try {

        if (m_dataPoints.isEmpty()) {

            return;
        }
        
        const DataPoint& last = m_dataPoints.constLast();

        // Validate position
        if (std::isnan(pos.x()) || std::isnan(pos.y()) ||
            std::isinf(pos.x()) || std::isinf(pos.y())) {

            return;
        }

        // Etykieta z wartością
        const bool scientific = (last.value != 0.0 && std::abs(last.value) < 0.01)
            || std::abs(last.value) >= 1e9;
        const QString number = scientific ? QString::number(last.value, 'g', 6)
                                          : QString::number(last.value, 'f', 2);
        const QString valueText = m_unit.isEmpty() ? number : number + QStringLiteral(" ") + m_unit;
        const QRectF area = plotArea();
        const auto labelMetrics = painter.fontMetrics();
        const double labelWidth = labelMetrics.horizontalAdvance(valueText) + 12.0;
        const double labelHeight = labelMetrics.height() + 8.0;
        if (labelWidth > area.width() || labelHeight > area.height()) return;

        // Prefer the right of the sample, but flip near the right edge.
        // Keep the entire value and unit visible without covering the point.
        double left = pos.x() + 8.0;
        if (left + labelWidth > area.right()) left = pos.x() - labelWidth - 8.0;
        double top = pos.y() - labelHeight - 8.0;
        if (top < area.top()) top = pos.y() + 8.0;
        const QRectF textRect(qBound(area.left(), left, area.right() - labelWidth),
                              qBound(area.top(), top, area.bottom() - labelHeight),
                              labelWidth, labelHeight);
        painter.setPen(m_textColor);
        painter.setBrush(m_bgColor);
        painter.drawRoundedRect(textRect, 4, 4);
        painter.drawText(textRect, Qt::AlignCenter, valueText);

    } catch (const std::exception& e) {

        throw;
    } catch (...) {

        throw;
    }
}

QPointF GraphWidget::dataToScreen(const DataPoint& point) const
{
    try {
        const QRectF area = plotArea();
        if (area.width() <= 0 || area.height() <= 0)
            return QPointF(0, 0);
        const qint64 msRange = static_cast<qint64>(m_timeRangeSeconds) * 1000;
        const double yRange = m_yMax - m_yMin;
        if (msRange <= 0 || !std::isfinite(yRange) || yRange <= 0.0)
            return QPointF(0, 0);
        const QDateTime now = m_renderNow.isValid()
            ? m_renderNow : QDateTime::currentDateTime();
        return projectGraphPoint(point.timestamp, point.value, area, now.toMSecsSinceEpoch(),
                                 msRange, m_yMin, m_yMax, yRange);
    } catch (...) {
        return QPointF(0, 0);
    }
}

QPointF GraphWidget::screenToData(const QPointF& screenPos) const
{
    QRectF area = plotArea();
    
    double xRatio = (screenPos.x() - area.left()) / area.width();
    xRatio = qBound(0.0, xRatio, 1.0);
    
    double yRatio = 1.0 - (screenPos.y() - area.top()) / area.height();
    yRatio = qBound(0.0, yRatio, 1.0);
    
    QDateTime now = QDateTime::currentDateTime();
    qint64 msNow = now.toMSecsSinceEpoch();
    const qint64 msRange = static_cast<qint64>(m_timeRangeSeconds) * 1000;
    qint64 msPoint = msNow - msRange + static_cast<qint64>(xRatio * msRange);
    
    double value = m_yMin + yRatio * (m_yMax - m_yMin);
    
    QDateTime timestamp = QDateTime::fromMSecsSinceEpoch(msPoint);
    
    return QPointF(timestamp.toMSecsSinceEpoch(), value);
}

QRectF GraphWidget::plotArea() const
{
    if (!m_cacheValid) {
        m_plotAreaCache = QRectF(
            leftMargin(),
            topMargin(),
            width() - leftMargin() - rightMargin(),
            height() - topMargin() - bottomMargin()
        );
        m_cacheValid = true;
    }
    
    return m_plotAreaCache;
}

QString GraphWidget::getRenderStats() const
{
    QMutexLocker locker(&m_statsMutex);
    
    std::ostringstream oss;
    oss << "=== GraphWidget Statistics ===" << std::endl;
    oss << "Total data points added: " << m_totalDataPointsAdded.load() << std::endl;
    oss << "Current data points: " << m_dataPoints.size() << std::endl;
    oss << "Render count: " << m_renderCount.load() << std::endl;
    oss << "Error count: " << m_errorCount.load() << std::endl;
    oss << "Invalid point count: " << m_invalidPointCount.load() << std::endl;
    oss << "Last render time: " << m_lastRenderTimeMs << " ms" << std::endl;
    
    return QString::fromStdString(oss.str());
}

void GraphWidget::resetRenderStats()
{
    QMutexLocker locker(&m_statsMutex);
    
    m_renderCount = 0;
    m_errorCount = 0;
    m_invalidPointCount = 0;
    m_lastRenderTimeMs = 0;
    m_totalDataPointsAdded = 0;
    
    core::DebugManager::instance().sendDebugMessage(
        "GraphWidget statistics reset",
        core::DebugLevel::INFO,
        "GraphWidget::resetRenderStats"
    );
}

} // namespace gui
