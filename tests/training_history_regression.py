#!/usr/bin/env python3
"""Guard the desktop training-history schema and atomic persistence path."""
from pathlib import Path

source = Path("src/tab/TrainingAnalyticsWidget.cpp").read_text(encoding="utf-8")
start = source.index("void TrainingAnalyticsWidget::saveCurrentSession")
end = source.index("void TrainingAnalyticsWidget::rebuildSummary", start)
save = source[start:end]
for field in (
    '"schema_version"', '"exercises"', '"series"', '"repetitions"',
    '"start_timestamp_ms"', '"end_timestamp_ms"', '"duration_ms"',
    '"time_to_peak_ms"', '"peak_force_n"', '"mean_force_n"',
    '"sample_count"', '"samples"', '"timestamp_ms"', '"force_n"', '"game_points"',
):
    if field not in save:
        raise SystemExit(f"Training session history is missing {field}")
if "QSaveFile" not in save or "!file.commit()" not in save:
    raise SystemExit("Training history must use atomic file replacement")
if "QFileDevice::ReadOwner | QFileDevice::WriteOwner" not in save:
    raise SystemExit("Training history must use owner-only file permissions")
widget = Path("src/tab/TrainingAnalyticsWidget.cpp").read_text(encoding="utf-8")

# Training result tables allow resizing, keep the full cell text accessible,
# and do not rescan all history rows on every repaint.
assert '#include <QFontMetrics>' in widget
assert 'void configureResultColumns(QTableWidget* table)' in widget
assert 'header->setSectionResizeMode(QHeaderView::Interactive);' in widget
assert 'header->setResizeContentsPrecision(100);' in widget
assert 'header->setStretchLastSection(false);' in widget
assert 'table->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);' in widget
assert 'table->setTextElideMode(Qt::ElideRight);' in widget
assert 'qBound(84, metrics.horizontalAdvance(heading->text()) + 32, 240)' in widget
assert 'configureResultColumns(table);' in widget
assert 'configureResultColumns(m_historyTable);' in widget
assert 'item->setToolTip(values[column]);' in widget
assert 'QHeaderView::ResizeToContents' not in widget

if "bool TrainingAnalyticsWidget::beginSession()" not in widget:
    raise SystemExit("Training session must snapshot its history destination at start")
if "m_activeSessionHistoryFilePath" not in save:
    raise SystemExit("Session save must use the original patient destination")
if "m_sessionInProgress" not in widget or "!m_sessionInProgress" not in widget:
    raise SystemExit("Manual save must not finalize an actively checkpointed session")
if "saveSessionCheckpoint" not in widget or "session_id" not in save or "in_progress" not in save or '"execution_state"' not in save:
    raise SystemExit("Active sessions must be checkpointed and updated in place")
if "saveSessionAutomatically" not in save:
    raise SystemExit("Interrupted sessions must be saved automatically")
if "repetitions > 0 ? weightedPeak / repetitions : 0.0" not in save:
    raise SystemExit("Sessions interrupted before the first repetition must be persisted")
if "m_saveHistoryButton->setEnabled(m_historyReadable && !m_sessionSaved)" not in save:
    raise SystemExit("Failed automatic saves must expose a retry action")
if "rebuildForceTraceChart(restored)" not in widget or "rebuildForceTraceChart(stats)" not in widget:
    raise SystemExit("Training analytics must render force-time traces for live and restored sessions")
main = Path("src/gui/MainWindow.cpp").read_text(encoding="utf-8")
if "MeasurementTab::measurementStarted" not in main or "MeasurementTab::measurementStopped" not in main:
    raise SystemExit("Patient switching must be locked during measurement acquisition")

# A file that reported a read error is not an authoritative empty history.
load = widget[widget.index("void TrainingAnalyticsWidget::loadHistory()"):
              widget.index("void TrainingAnalyticsWidget::rebuildHistoryTable()")]
read = load.index("file.readAll()")
status = load.index("file.error() == QFileDevice::NoError", read)
failure = load.index("if (!readOk)", status)
decode = load.index("QJsonDocument::fromJson", failure)
failure_branch = load[failure:decode]
assert "m_historyReadable = false" in failure_branch
assert "m_saveHistoryButton->setEnabled(false)" in failure_branch
assert "return;" in failure_branch

# Missing historical measurements are not measured zeros.
history_view = widget[widget.index("void TrainingAnalyticsWidget::rebuildHistoryTable()"):
                      widget.index("void TrainingAnalyticsWidget::onHistoryEntryActivated(")]
assert 'readNonnegativeInt(value, number) ? QString::number(number) : missing' in history_view
assert "readFinite(value, number) ? QString::number(number, 'f', 2) : missing" in history_view
assert 'const QString missing = tr("Brak danych");' in history_view
assert 'countText(entry.value("duration_seconds"))' in history_view
assert 'countText(entry.value("active_duration_seconds"))' in history_view
assert 'countText(entry.value("exercise_count"))' in history_view
assert 'countText(entry.value("series_count"))' in history_view
assert 'countText(entry.value("repetition_count"))' in history_view
assert 'countText(entry.value("game_points"))' in history_view
assert 'forceText(entry.value("average_peak_force_n"))' in history_view
assert 'forceText(entry.value("maximum_peak_force_n"))' in history_view
assert 'm_historyTable, &QTableWidget::cellActivated' in widget
assert 'm_historyTable->setAccessibleName(' in widget
assert 'm_seriesTable->setAccessibleName(' in widget
assert 'm_repetitionTable->setAccessibleName(' in widget


# No force readings are displayed when the summary has no repetitions.
summary_view = widget[widget.index("void TrainingAnalyticsWidget::rebuildSummary("):
                      widget.index("void TrainingAnalyticsWidget::rebuildSeriesTable(")]
assert 'const QString missing = tr("Brak odczytu");' in summary_view
assert "repetitionCount > 0 && std::isfinite(average)" in summary_view
assert "repetitionCount > 0 && std::isfinite(peakMaximum)" in summary_view
assert '.arg(averageText).arg(maximumText).arg(gamePoints)' in summary_view
assert 'm_summaryLabel->setTextFormat(Qt::PlainText);' in widget
assert 'm_summaryLabel->setAccessibleName(tr("Podsumowanie sesji treningowej"));' in widget


# The chart legend describes actual plotted series, not empty exercises.
peak_view = widget[widget.index("void TrainingAnalyticsWidget::rebuildPeakChart("):
                   widget.index("void TrainingAnalyticsWidget::rebuildForceTraceChart(")]
trace_view = widget[widget.index("void TrainingAnalyticsWidget::rebuildForceTraceChart("):]
assert 'chart->legend()->setVisible(chart->series().size() > 1);' in peak_view
assert 'axisX->setLabelFormat(QStringLiteral("%d"));' in peak_view
assert 'axisX->setTickType(QtCharts::QValueAxis::TicksDynamic);' in peak_view
assert 'axisX->setTickInterval(qMax(1, maximumRepetitions / 6 + (maximumRepetitions % 6 != 0)));' in peak_view
assert 'tr("Siła szczytowa — brak prawidłowych powtórzeń")' in peak_view
assert 'tr("Przebieg siły — brak zapisanych prawidłowych próbek")' in trace_view
assert 'tr("Przebieg siły — %1 przebiegów (legenda ukryta)")' in trace_view

print("Complete training history and patient-context regression passed")
