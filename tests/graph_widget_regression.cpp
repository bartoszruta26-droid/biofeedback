#include "gui/GraphWidget.hpp"

#include <QApplication>
#include <QImage>
#include <QDateTime>
#include <QMouseEvent>
#include <iostream>
#include <limits>

namespace {
class PaintCounter : public QObject
{
public:
    int count{0};
    bool eventFilter(QObject* object, QEvent* event) override
    {
        if (event->type() == QEvent::Paint) ++count;
        return QObject::eventFilter(object, event);
    }
};
}

int main(int argc, char** argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QApplication app(argc, argv);

    // Unchanged presentation settings must not schedule an idle repaint.
    // Changed settings and an explicit refresh still repaint.
    {
        gui::GraphWidget style;
        style.resize(800, 420);
        PaintCounter paintCounter;
        style.installEventFilter(&paintCounter);
        style.show();
        QApplication::processEvents();
        QApplication::sendPostedEvents(&style, QEvent::UpdateRequest);
        const auto verifySetting = [&](const auto& apply) {
            const int before = paintCounter.count;
            apply();
            QApplication::sendPostedEvents(&style, QEvent::UpdateRequest);
            if (paintCounter.count <= before) return false;
            const int after = paintCounter.count;
            apply();
            QApplication::sendPostedEvents(&style, QEvent::UpdateRequest);
            return paintCounter.count == after;
        };
        const auto revision = style.dataRevision();
        if (!verifySetting([&] { style.setTitle(QStringLiteral("Synthetic title")); })) return 49;
        if (!verifySetting([&] { style.setYLabel(QStringLiteral("Synthetic axis")); })) return 50;
        if (!verifySetting([&] { style.setUnit(QStringLiteral("count")); })) return 51;
        if (!verifySetting([&] { style.setLineColor(QColor(13, 27, 45)); })) return 52;
        if (!verifySetting([&] { style.setFillColor(QColor(13, 27, 45, 50)); })) return 53;
        if (!verifySetting([&] { style.setShowGrid(false); })) return 54;
        if (!verifySetting([&] { style.setShowValues(true); })) return 55;
        if (!verifySetting([&] { style.setYRange(-25.0, 75.0, false); })) return 57;
        if (!verifySetting([&] { style.setYRange(0.0, 100.0, true); })) return 67;
        if (!style.isAutoScaling() || style.yMinimum() != 0.0 || style.yMaximum() != 100.0) return 68;
        const int beforeRefresh = paintCounter.count;
        style.refresh();
        QApplication::sendPostedEvents(&style, QEvent::UpdateRequest);
        if (paintCounter.count <= beforeRefresh || style.dataRevision() != revision) return 56;
    }

    // Horizontal input, scroll phases and saturated wheel steps are no-ops.
    {
        gui::GraphWidget wheelGraph;
        wheelGraph.setTimeRange(60);
        int notifications = 0;
        QObject::connect(&wheelGraph, &gui::GraphWidget::yRangeChanged, &wheelGraph,
                         [&](double, double) { ++notifications; });
        const auto sendWheel = [&](QPoint delta, Qt::ScrollPhase phase = Qt::NoScrollPhase) {
            QWheelEvent event(QPointF(100, 100), QPointF(100, 100), QPoint(), delta,
                              Qt::NoButton, Qt::NoModifier, phase, false);
            QApplication::sendEvent(&wheelGraph, &event);
        };
        const auto revision = wheelGraph.dataRevision();
        sendWheel(QPoint(120, 0));
        sendWheel(QPoint(), Qt::ScrollBegin);
        sendWheel(QPoint(), Qt::ScrollEnd);
        if (wheelGraph.timeRange() != 60 || notifications != 0 ||
            wheelGraph.dataRevision() != revision) return 58;
        sendWheel(QPoint(0, 120));
        if (wheelGraph.timeRange() != 55 || notifications != 1) return 59;
        sendWheel(QPoint(0, -120));
        if (wheelGraph.timeRange() != 60 || notifications != 2) return 60;
        wheelGraph.setTimeRange(5);
        sendWheel(QPoint(0, 120));
        wheelGraph.setTimeRange(300);
        sendWheel(QPoint(0, -120));
        if (wheelGraph.timeRange() != 300 || notifications != 2) return 61;
        wheelGraph.setTimeRange(600);
        sendWheel(QPoint(0, -120));
        if (wheelGraph.timeRange() != 600 || notifications != 2) return 62;
        wheelGraph.setTimeRange(1);
        sendWheel(QPoint(0, 120));
        if (wheelGraph.timeRange() != 1 || notifications != 2) return 63;
    }

    // Revision must track changes to the content, not just its size or paint count.
    {
        gui::GraphWidget revisionGraph;
        revisionGraph.setTimeRange(300);
        const auto initial = revisionGraph.dataRevision();
        revisionGraph.clear();
        revisionGraph.setShowGrid(false);
        revisionGraph.addDataPoint(std::numeric_limits<double>::quiet_NaN());
        revisionGraph.addDataPoint(std::numeric_limits<double>::infinity());
        revisionGraph.addDataPoint(-std::numeric_limits<double>::infinity());
        if (revisionGraph.dataRevision() != initial) return 19;
        const auto now = QDateTime::currentDateTime();
        revisionGraph.addDataPoint(3.0, now.addSecs(-120));
        const auto added = revisionGraph.dataRevision();
        if (added == initial) return 20;
        revisionGraph.addDataPoint(4.0, now);
        const auto beforePrune = revisionGraph.dataRevision();
        if (beforePrune == added) return 21;
        revisionGraph.setTimeRange(60);
        const auto pruned = revisionGraph.dataRevision();
        if (pruned == beforePrune || revisionGraph.dataPointCount() != 1) return 22;
        revisionGraph.pruneOldData();
        if (revisionGraph.dataRevision() != pruned) return 23;
        revisionGraph.clear();
        if (revisionGraph.dataRevision() == pruned || revisionGraph.dataPointCount() != 0) return 24;
    }

    {
        QWidget parent;
        gui::GraphWidget child(&parent);
        auto* prune = child.findChild<QTimer*>("graphPruneTimer");
        auto* paint = child.findChild<QTimer*>("graphPresentationTimer");
        if (!prune || !paint || prune->isActive() || paint->isActive()) return 26;
        const auto now = QDateTime::currentDateTime();
        child.addDataPoint(3.0, now);
        if (!prune->isActive() || paint->isActive() || child.dataPointCount() != 1) return 27;
        parent.show();
        child.show();
        child.addDataPoint(4.0, now);
        if (!paint->isActive()) return 28;
        parent.hide();
        if (paint->isActive() || !prune->isActive()) return 29;
        child.clear();
        if (prune->isActive() || paint->isActive()) return 30;
        child.addDataPoint(1.0, now.addSecs(-120));
        if (!prune->isActive() || paint->isActive()) return 31;
        child.pruneOldData();
        if (child.dataPointCount() != 0 || prune->isActive()) return 32;
    }

    gui::GraphWidget graph;
    graph.resize(800, 420);
    graph.show();
    graph.setTimeRange(300);

    QTimer* presentation = graph.findChild<QTimer*>(QStringLiteral("graphPresentationTimer"));
    if (!presentation || !presentation->isSingleShot() || presentation->isActive()
        || presentation->interval() != 16) {
        std::cerr << "Graph presentation must coalesce samples without idle repainting\n";
        return 4;
    }
    const QDateTime start = QDateTime::currentDateTime();
    constexpr int sampleCount = 33050;
    for (int i = 0; i < sampleCount; ++i) {
        // Insert a deliberately out-of-order timestamp once. Hover lookup
        // must switch to its safe fallback rather than binary-searching
        // a sequence that is no longer sorted.
        const qint64 offsetMs = (i == 6500) ? -5000 : static_cast<qint64>(i) * 12;
        const double value = (i == 6499 || i == 6501) ? 95.0 : 20.0 + (i % 17);
        graph.addDataPoint(value, start.addMSecs(offsetMs));
    }

    if (!presentation->isActive()) {
        std::cerr << "Sample-driven paint was not scheduled\\n";
        return 5;
    }

    if (graph.dataPointCount() != 32000) {
        std::cerr << "Graph buffer cap violated: " << graph.dataPointCount()
                  << " points (expected 32000)\n";
        return 1;
    }

    // At the buffer cap, appending changes content even with unchanged count.
    const auto cappedRevision = graph.dataRevision();
    graph.addDataPoint(11.0, start.addSecs(500));
    if (graph.dataRevision() == cappedRevision || graph.dataPointCount() != 32000) return 25;

    const QVector<gui::DataPoint> samples = graph.getData();
    if (samples.size() != 32000 || samples.isEmpty()) {
        std::cerr << "Graph data export is inconsistent\n";
        return 2;
    }

    QImage frame(graph.size(), QImage::Format_ARGB32_Premultiplied);
    frame.fill(Qt::transparent);
    graph.render(&frame);
    // Exercise the timestamp-order fallback in cursor hit-testing.
    QMouseEvent moveEvent(QEvent::MouseMove, QPointF(400.0, 200.0),
                          Qt::NoButton, Qt::NoButton, Qt::NoModifier);
    QApplication::sendEvent(&graph, &moveEvent);
    if (frame.isNull() || frame.pixelColor(0, 0).alpha() == 0) {
        std::cerr << "Graph render produced a null image\n";
        return 3;
    }

    std::cout << "GraphWidget regression passed: bounded buffer, out-of-order "
                 "timestamps and offscreen render ("
              << samples.size() << " points)\n";
    graph.clear();
    if (presentation->isActive() || graph.dataPointCount() != 0) {
        std::cerr << "Clear must cancel pending sample repaint and empty the graph\\n";
        return 6;
    }
    // A stopped acquisition stream must still repaint on entering a hover.
    {
        gui::GraphWidget idle;
        idle.resize(800, 420);
        idle.setTimeRange(300);
        idle.setYRange(0.0, 100.0);
        idle.addDataPoint(50.0, QDateTime::currentDateTime().addSecs(-150));
        idle.findChild<QTimer*>(QStringLiteral("graphPresentationTimer"))->stop();
        PaintCounter paintCounter;
        idle.installEventFilter(&paintCounter);
        idle.show();
        QApplication::processEvents();
        QApplication::sendPostedEvents(nullptr, QEvent::UpdateRequest);
        const int beforeMiss = paintCounter.count;
        QMouseEvent miss(QEvent::MouseMove, QPointF(100.0, 100.0),
                         Qt::NoButton, Qt::NoButton, Qt::NoModifier);
        QApplication::sendEvent(&idle, &miss);
        QApplication::sendPostedEvents(nullptr, QEvent::UpdateRequest);
        if (paintCounter.count != beforeMiss) return 64;
        const int before = paintCounter.count;
        bool hit = false;
        QObject::connect(&idle, &gui::GraphWidget::hovered, &idle,
                         [&](const gui::DataPoint&, const QPointF&) { hit = true; });
        QMouseEvent idleHover(QEvent::MouseMove, QPointF(420.0, 205.0),
                              Qt::NoButton, Qt::NoButton, Qt::NoModifier);
        QApplication::sendEvent(&idle, &idleHover);
        QApplication::sendPostedEvents(nullptr, QEvent::UpdateRequest);
        QApplication::processEvents();
        if (!hit || paintCounter.count <= before) {
            std::cerr << "Hover must schedule a repaint without incoming samples\n";
            return 17;
        }
        const int beforeExit = paintCounter.count;
        QApplication::sendEvent(&idle, &miss);
        QApplication::sendPostedEvents(nullptr, QEvent::UpdateRequest);
        if (paintCounter.count <= beforeExit) return 65;
        const int afterExit = paintCounter.count;
        QApplication::sendEvent(&idle, &miss);
        QEvent leave(QEvent::Leave);
        QApplication::sendEvent(&idle, &leave);
        QApplication::sendPostedEvents(nullptr, QEvent::UpdateRequest);
        if (paintCounter.count != afterExit) return 66;
    }
    // A hover marker from a cleared dataset must not reappear when a new
    // sample arrives. Verify both the real hover path and the rendered result.
    gui::GraphWidget next;
    next.resize(800, 420);
    next.setTimeRange(300);
    next.setYRange(0.0, 100.0);
    const QDateTime middle = QDateTime::currentDateTime().addSecs(-150);
    next.addDataPoint(50.0, middle);
    bool hovered = false;
    QObject::connect(&next, &gui::GraphWidget::hovered, &next,
                     [&](const gui::DataPoint&, const QPointF&) { hovered = true; });
    QMouseEvent hoverEvent(QEvent::MouseMove, QPointF(420.0, 205.0),
                           Qt::NoButton, Qt::NoButton, Qt::NoModifier);
    QApplication::sendEvent(&next, &hoverEvent);
    const auto hasHoverMarker = [&next]() {
        QImage image(next.size(), QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::transparent);
        next.render(&image);
        const QRgb marker = qRgb(255, 100, 100);
        for (int y = 0; y < image.height(); ++y)
            for (int x = 0; x < image.width(); ++x)
                if (image.pixel(x, y) == marker) return true;
        return false;
    };
    if (!hovered || !hasHoverMarker()) {
        std::cerr << "Regression setup must highlight a real old sample\n";
        return 7;
    }
    next.clear();
    next.addDataPoint(10.0, middle);
    if (hasHoverMarker()) {
        std::cerr << "Cleared sample must not remain highlighted in the new dataset\n";
        return 8;
    }
    // Clearing sample history must not change a manually configured force axis.
    next.clear();
    next.setYRange(0.0, 200.0);
    next.clear();
    next.addDataPoint(100.0, middle);
    hovered = false;
    QApplication::sendEvent(&next, &hoverEvent);
    if (next.isAutoScaling() || !hovered || !hasHoverMarker()) {
        std::cerr << "Clear must preserve manual Y-axis range\n";
        return 14;
    }
    // A malformed fixed range must not silently disable automatic scaling.
    next.setYRange(0.0, 100.0, true);
    next.setYRange(100.0, 0.0, false);
    if (!next.isAutoScaling()) {
        std::cerr << "Rejected Y-axis range must preserve scaling mode\n";
        return 15;
    }
    next.setYRange(0.0, 100.0);
    // The marker must also disappear when retention removes its sample.
    next.clear();
    next.addDataPoint(50.0, middle);
    QApplication::sendEvent(&next, &hoverEvent);
    if (!hasHoverMarker()) return 9;
    next.addDataPoint(10.0, QDateTime::currentDateTime());
    next.setTimeRange(60);
    if (next.dataPointCount() != 1 || hasHoverMarker()) {
        std::cerr << "Pruning must remove the expired hover marker\n";
        return 10;
    }
    next.clear();
    next.setTimeRange(300);
    next.addDataPoint(50.0, middle);
    QApplication::sendEvent(&next, &hoverEvent);
    if (!hasHoverMarker()) return 11;
    const auto recent = QDateTime::currentDateTime();
    for (int i = 0; i < 32000; ++i)
        next.addDataPoint(10.0, recent);
    if (next.dataPointCount() != 32000 || hasHoverMarker()) {
        std::cerr << "Buffer eviction must remove the evicted hover marker\n";
        return 12;
    }
    // Public time ranges can exceed the signed 32-bit millisecond range.
    next.clear();
    const int longRange = std::numeric_limits<int>::max();
    next.setTimeRange(longRange);
    next.setYRange(0.0, 100.0);
    const auto longMiddle = QDateTime::currentDateTime().addSecs(-static_cast<qint64>(longRange) / 2);
    next.addDataPoint(50.0, longMiddle);
    hovered = false;
    QApplication::sendEvent(&next, &hoverEvent);
    if (next.timeRange() != longRange || !hovered || !hasHoverMarker()) {
        std::cerr << "Long time range must support valid coordinate conversion and hit-testing\n";
        return 13;
    }
    // The very first sample in a new automatic range must be visible at
    // its actual position, rather than clipped to the default 0..100 scale.
    next.setTimeRange(300);
    next.setYRange(0.0, 100.0, true);
    for (double initial : {-500.0, 500.0}) {
        next.clear();
        next.addDataPoint(initial, QDateTime::currentDateTime().addSecs(-150));
        hovered = false;
        QApplication::sendEvent(&next, &hoverEvent);
        if (!hovered || !hasHoverMarker()) {
            std::cerr << "Initial automatic axis must include the first sample\n";
            return 16;
        }
    }
    // A valid small fixed axis must use its own span, not an arbitrary
    // 100-unit fallback. The middle sample remains at the vertical midpoint.
    next.clear();
    next.setYRange(0.0, 0.000002, false);
    next.addDataPoint(0.000001, QDateTime::currentDateTime().addSecs(-150));
    hovered = false;
    QApplication::sendEvent(&next, &hoverEvent);
    if (!hovered || !hasHoverMarker()) {
        std::cerr << "Narrow manual axis must preserve coordinate accuracy\n";
        return 18;
    }
    // Read-only graph operations must not detach a shared presentation buffer.
    // Exercise both chronological and out-of-order retention paths.
    for (bool monotonic : {true, false}) {
        gui::GraphWidget readOnly;
        readOnly.resize(800, 420);
        readOnly.setTimeRange(300);
        const auto now = QDateTime::currentDateTime();
        readOnly.addDataPoint(20.0, now.addSecs(monotonic ? -20 : -10));
        readOnly.addDataPoint(30.0, now.addSecs(monotonic ? -10 : -20));
        const auto snapshot = readOnly.getData();
        const auto revision = readOnly.dataRevision();
        if (snapshot.size() != 2) return 33;
        auto remainsShared = [&]() {
            return readOnly.getData().constData() == snapshot.constData()
                && readOnly.dataRevision() == revision;
        };
        readOnly.pruneOldData();
        if (!remainsShared()) return 34;
        readOnly.setYRange(0.0, 100.0, true);
        if (!remainsShared()) return 35;
        QImage image(readOnly.size(), QImage::Format_ARGB32_Premultiplied);
        readOnly.render(&image);
        if (!remainsShared()) return 36;
        QMouseEvent move(QEvent::MouseMove, QPointF(400.0, 200.0),
                         Qt::NoButton, Qt::NoButton, Qt::NoModifier);
        QApplication::sendEvent(&readOnly, &move);
        if (!remainsShared()) return 37;
        readOnly.addDataPoint(40.0, now);
        if (snapshot.size() != 2 || snapshot.constLast().value != 30.0
            || readOnly.dataPointCount() != 3
            || readOnly.getData().constData() == snapshot.constData()) return 38;
    }
    // An out-of-order buffer can expire to a singleton or become empty.
    // New ordered points must keep their order and revision through pruning.
    for (bool keepRecent : {false, true}) {
        gui::GraphWidget order;
        order.setTimeRange(300);
        const auto now = QDateTime::currentDateTime();
        order.addDataPoint(3.0, now.addSecs(keepRecent ? -10 : -100));
        order.addDataPoint(4.0, now.addSecs(-200));
        order.setTimeRange(60);
        if (order.dataPointCount() != (keepRecent ? 1 : 0)) return 46;
        order.addDataPoint(5.0, now.addSecs(-5));
        order.addDataPoint(6.0, now);
        const auto revision = order.dataRevision();
        const auto snapshot = order.getData();
        order.pruneOldData();
        if (order.dataRevision() != revision ||
            order.getData().constData() != snapshot.constData() ||
            snapshot.size() != (keepRecent ? 3 : 2) ||
            snapshot.constLast().value != 6.0) return 47;
        // A later delayed sample must still invalidate the ordered fast path.
        order.addDataPoint(7.0, now.addSecs(-120));
        order.pruneOldData();
        if (order.dataPointCount() != snapshot.size() ||
            order.getData().constLast().value != 6.0) return 48;
    }
    // Compare every explicit autoscale with a full scan of the retained data.
    {
        gui::GraphWidget extrema;
        extrema.setTimeRange(300);
        const auto now = QDateTime::currentDateTime();
        const auto verifyRange = [&]() {
            extrema.setYRange(0.0, 100.0, true);
            const auto samples = extrema.getData();
            if (samples.isEmpty())
                return extrema.yMinimum() == 0.0 && extrema.yMaximum() == 100.0;
            double lo = samples.constFirst().value, hi = lo;
            for (const auto& point : samples) {
                lo = std::min(lo, point.value);
                hi = std::max(hi, point.value);
            }
            const double span = hi - lo < 0.001 ? 100.0 : hi - lo;
            return extrema.yMinimum() == lo - 0.1 * span
                && extrema.yMaximum() == hi + 0.1 * span;
        };
        extrema.addDataPoint(-100.0, now.addSecs(-120));
        extrema.addDataPoint(3.0, now.addSecs(-100));
        extrema.addDataPoint(50.0, now);
        if (!verifyRange()) return 39;
        extrema.setTimeRange(60);
        if (!verifyRange() || extrema.dataPointCount() != 1) return 40;
        extrema.setYRange(-200.0, 200.0, false);
        extrema.addDataPoint(-20.0, now);
        extrema.addDataPoint(500.0, now.addSecs(-120)); // out of order
        if (!verifyRange()) return 41;
        extrema.pruneOldData();
        if (!verifyRange() || extrema.dataPointCount() != 2) return 42;
        extrema.clear();
        if (!verifyRange()) return 43;
        extrema.setTimeRange(300);
        extrema.addDataPoint(-1000.0, now);
        for (int i = 0; i < 32000; ++i)
            extrema.addDataPoint(1.0 + i % 11, now);
        if (extrema.dataPointCount() != 32000 || !verifyRange()) return 44;
        extrema.clear();
        extrema.addDataPoint(-500.0, now);
        for (int i = 0; i < 8; ++i) extrema.addDataPoint(500.0, now);
        if (extrema.yMinimum() != -600.0 || extrema.yMaximum() != 600.0)
            return 45; // existing eight-sample autoscale cadence
    }

    // Exercise a new sample at the right edge and both vertical extremes,
    // with an unusually long title and the smallest supported graph size.
    {
        gui::GraphWidget labels;
        labels.resize(400, 300);
        labels.setTimeRange(60);
        labels.setTitle(QString(180, QChar('X')));
        labels.setYLabel(QStringLiteral("Force"));
        labels.setUnit(QStringLiteral("N"));
        labels.setYRange(-100.0, 100.0, false);
        for (double value : {-100.0, 100.0, 0.00001}) {
            labels.clear();
            labels.addDataPoint(value, QDateTime::currentDateTime());
            const auto revision = labels.dataRevision();
            QImage frame(labels.size(), QImage::Format_ARGB32_Premultiplied);
            frame.fill(Qt::transparent);
            labels.render(&frame);
            if (frame.isNull() || frame.pixelColor(0, 0).alpha() == 0
                || labels.dataRevision() != revision || labels.dataPointCount() != 1
                || labels.getData().constLast().value != value) return 69;
        }
    }
    // Cached grid geometry must be refreshed after a resize, even when
    // the intervening paint happened with the grid hidden.
    {
        gui::GraphWidget cached;
        gui::GraphWidget fresh;
        const auto now = QDateTime::currentDateTime();
        for (auto* graph : {&cached, &fresh}) {
            graph->setTimeRange(300);
            graph->setYRange(0.0, 100.0, false);
            graph->addDataPoint(50.0, now);
        }
        const auto interior = [](gui::GraphWidget& graph) {
            QImage frame(graph.size(), QImage::Format_ARGB32_Premultiplied);
            frame.fill(Qt::transparent);
            graph.render(&frame);
            // Exclude axis labels, borders and the right-edge sample.
            return frame.copy(70, 50, graph.width() - 150, graph.height() - 120);
        };
        cached.resize(400, 300);
        const auto initial = interior(cached);
        cached.setShowGrid(false);
        if (initial == interior(cached)) return 76;
        for (const auto& size : {QSize(640, 420), QSize(480, 340), QSize(400, 300)}) {
            cached.setShowGrid(false);
            cached.resize(size);
            const auto hidden = interior(cached);
            cached.setShowGrid(true);
            fresh.resize(size);
            const auto shown = interior(cached);
            if (shown == hidden || shown != interior(fresh)) return 77;
        }
    }
    // An empty graph still identifies the quantity and unit being observed.
    // Compare the actual painted header regions, independently of font rasterization.
    {
        gui::GraphWidget empty;
        empty.resize(400, 300);
        empty.setTitle(QString());
        empty.setYLabel(QString());
        empty.setUnit(QString());
        const auto snapshot = [&]() {
            QImage frame(empty.size(), QImage::Format_ARGB32_Premultiplied);
            frame.fill(Qt::transparent);
            empty.render(&frame);
            return frame;
        };
        const auto blank = snapshot();
        const auto revision = empty.dataRevision();
        empty.setTitle(QStringLiteral("Synthetic signal"));
        empty.setYLabel(QStringLiteral("Force"));
        empty.setUnit(QStringLiteral("N"));
        const auto labelled = snapshot();
        if (blank.copy(60, 2, 320, 18) == labelled.copy(60, 2, 320, 18)) return 70;
        if (blank.copy(60, 20, 320, 16) == labelled.copy(60, 20, 320, 16)) return 71;
        empty.setUnit(QStringLiteral("kgf"));
        const auto changedUnit = snapshot();
        if (changedUnit.copy(60, 20, 320, 16) == labelled.copy(60, 20, 320, 16)) return 72;
        // Changing axis ranges while empty must not introduce numeric/time ticks.
        empty.setYRange(-9876.0, 54321.0, false);
        if (snapshot() != changedUnit) return 74;
        empty.setTimeRange(300);
        if (snapshot() != changedUnit) return 75;
        if (empty.dataPointCount() != 0 || empty.dataRevision() != revision) return 73;
    }
    return 0;
}
