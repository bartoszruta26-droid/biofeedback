#!/usr/bin/env python3
"""Static lifecycle regression checks for the Qt measurement tab."""
from pathlib import Path

source = Path("src/tab/MeasurementTab.cpp").read_text(encoding="utf-8")
header = Path("include/tab/MeasurementTab.hpp").read_text(encoding="utf-8")
training_source = Path("src/tab/TrainingTab.cpp").read_text(encoding="utf-8")
training_header = Path("include/tab/TrainingTab.hpp").read_text(encoding="utf-8")

for label, content in (("implementation", source), ("header", header)):
    if "connectToArduinoAsync" in content:
        raise SystemExit(f"{label}: obsolete automatic-connect worker remains")

if "std::thread" in source or ".detach()" in source:
    raise SystemExit("MeasurementTab must not launch an unowned background thread")

if "processSample(data)" in source:
    raise SystemExit("MeasurementTab must not ingest a sample already ingested by its adapter")

# A connected sensor must remain visible on the live plot before a
# recording session is started; preview samples must use the device clock.
for required in (
    "if (!m_isMeasuring) {",
    "m_hasPreviewTimestampOrigin",
    "m_forcePlot->addSample(previewValue",
    "PODGLĄD NA ŻYWO",
    "ADC — brak kalibracji",
):
    if required not in source and required not in header:
        raise SystemExit(f"Missing idle live-preview invariant: {required}")

# Hiding the archived trend view is not a destructive action.
trend_controls = source[source.index("m_chkShowTrends = new QCheckBox"):]
assert 'm_chkShowTrends->setToolTip(tr("Pokaż lub ukryj trendy zapisanych sesji. Ukrycie widoku nie usuwa sesji."));' in trend_controls
assert "m_chkShowTrends->setAccessibleDescription(m_chkShowTrends->toolTip());" in trend_controls
assert "connect(m_chkShowTrends, &QCheckBox::toggled, this, &MeasurementTab::onShowTrends);" in trend_controls

if "MeasurementSerialAdapter" not in source:
    raise SystemExit("MeasurementTab must retain the shared measurement adapter")
if "m_repetitionDetector.process(deviceTimestampMs, forceValue, true, repetition)" not in source:
    raise SystemExit("MeasurementTab must use the shared repetition detector")
if "m_repetitionDetector.reset()" not in source:
    raise SystemExit("MeasurementTab must reset repetition state at session boundaries")

# The realtime pipeline must use a monotonic session clock and keep UI-only
# buffers bounded independently from the full JSON sample archive.
for required in (
    "QElapsedTimer m_sessionElapsedTimer",
    "m_sessionElapsedTimer.elapsed() / 1000.0",
    "m_sessionElapsedOffsetSeconds",
    "deviceElapsedMs = deviceTimestampMs - m_deviceTimestampOriginMs",
    "m_hasDeviceTimestampOrigin = false",
    "recorded.calibratedMassKg = calibratedMassKg",
    "sample.calibratedMassKg = sampleObj[\"calibratedMassKg\"].toDouble()",
    "constexpr int liveBufferCapacity = 10000",
    "m_recordedSamples.append(recorded)",
    "bool MeasurementTab::openSampleJournal()",
    "SampleJournalWriter m_sampleJournalWriter",
    "m_sampleJournalWriter.appendJson(record)",
    "m_totalDroppedMeasurementSamples",
    "sample.ingestMonotonicNs",
    "m_uiDispatchLatencyWindowMs",
    "Opóźnienie ingest→GUI [ms]: p50=%1, p95=%2, p99=%3",
    "dziennik trwały zachowuje pełny pomiar",
    "m_sampleJournalWriter.finish()",
    "m_sampleJournalWriter.isAccepting()",
    "recoverSampleJournals(dataDir)",
    "Never carry samples or a live journal across patient boundaries",
    "if (hasActivePatientData)\n        resetSession();",
    "if (m_patientId == id) return;",
    'header["firstSequence"] = static_cast<qint64>(m_journalNextSequence.load(std::memory_order_acquire))',
    'expectedSequence = object["firstSequence"].toVariant().toULongLong()',
    "Prefer a finalized JSON session over its still-present journal",
    "if (file.atEnd()) break;",
    "Materialize the recovered stream as a normal, selectable JSON",
    "QSaveFile recoveredFile(recoveredPath)",
    'record["recordType"] = "sample"',
    "void MeasurementTab::showCurrentMeasurementData()",
    "showCurrentMeasurementData();",
    "void MeasurementTab::updateBiomechanicalTable()",
    "m_elasticConstantInput->value()",
    "m_patientMassInput->value()",
    "recalculateBiomechanicalResults()",
    "m_biomechSeriesSelector->addItem",
    "m_biomechSeriesSelector->currentData().toInt()",
    'root["elasticConstantNPerM"] = session.elasticConstantNPerM',
    'root["patientMassKg"] = session.patientMassKg',
    'root["schemaVersion"] = 3',
    "currentSeries.biomechanicalParams =",
    "m_completedSeriesStats.last().seriesNumber == m_currentSeries",
    "currentSeries.seriesNumber = m_currentSeries",
    "m_currentSeries > 3",
    "stopMeasurement();\n            emit sessionFinished(m_completedSeriesStats);",
    "biomechanicalData.samples.emplace_back",
    "series.biomechanicalParams.assignValues(seriesValues)",
    "calculateAllParams(biomechanicalSeries)",
    'seriesObj["biomechanicalAvailability"] = seriesBiomechanicalAvailability',
    'repObj["biomechanicalInput"] = biomechanicalInput',
    'sampleObject["timestamp"] = static_cast<qint64>(sample.timestamp)',
    "m_forcePlot->addSample(sample.value, sample.elapsedTimeSeconds)",
    'root["samples"] = samplesArray',
    'const QJsonArray samplesArray = root["samples"].toArray()',
    "deserializeSessionFromJSON(jsonContent, false)",
    "if (includeSamples) {",
    "const QJsonArray biomechanicalSamples = biomechanicalInput[\"samples\"].toArray()",
    "currentSeries.reps.last().endTime -",
    "currentSeries.reps.first().startTime",
):
    if required not in source and required not in header:
        raise SystemExit(f"Missing realtime/archive invariant: {required}")

if "m_sampleJournal.write(" in source or "m_sampleJournal.flush(" in source:
    raise SystemExit("Disk I/O must be owned by SampleJournalWriter, not the GUI thread")
if "m_sampleJournalPendingWrites" in source or "QFile m_sampleJournal" in header:
    raise SystemExit("Legacy synchronous sample journal state remains in MeasurementTab")
# The recovery journal is only disposable after the JSON archive is committed
# and closing the journal succeeds. A write failure must return before either.
json_export = source[source.index("bool MeasurementTab::exportToJSON("):
                     source.index("bool MeasurementTab::importFromJSON(")]
export_gate = ("if (!file.open(QIODevice::WriteOnly) ||\n"
               "        file.write(payload) != payload.size() ||\n"
               "        !file.commit()) {")
assert export_gate in json_export, "partial JSON writes must not be committed"
before_close, after_close = json_export.split("closeSampleJournal();", 1)
failure = before_close[before_close.index(export_gate):]
assert "return false;" in failure.split("\n    }", 1)[0], (
    "failed JSON write or commit must return before the journal is closed")
assert "QFile::remove(m_sampleJournalPath)" not in before_close, (
    "JSON export must not remove its journal before committing and closing")
close_failed, removal = after_close.split("if (!m_sampleJournalPath.isEmpty())", 1)
assert "if (m_sampleJournalFailed)" in close_failed and "return true;" in close_failed, (
    "a saved JSON with a failed journal close must retain its recovery file")
assert "QFile::remove(m_sampleJournalPath)" in removal

# Recovery of an already-loaded session must stop at its validated header.
# Do not read its entire sample stream or materialize another archive.
journal_recovery = source[source.index("bool MeasurementTab::recoverSampleJournals("):
                          source.index("void MeasurementTab::ensureSessionClockStarted()")]
assert journal_recovery.index("loadedIds.insert(existing.sessionId)") < journal_recovery.index("for (const QString& fileName : journals)")
assert journal_recovery.index("session.patientId != m_patientId") < journal_recovery.index("if (loadedIds.contains(session.sessionId)) break;") < journal_recovery.index("validHeader = true;")
assert journal_recovery.index("if (loadedIds.contains(session.sessionId)) break;") < journal_recovery.index("RecordedMeasurementSample sample;")
assert journal_recovery.index("if (!validHeader || malformed || session.samples.isEmpty()) continue;") < journal_recovery.index("QSaveFile recoveredFile(recoveredPath)")
assert journal_recovery.index("loadedIds.insert(session.sessionId)") < journal_recovery.index("m_patientSessions.append(std::move(session));")
assert "std::any_of(" not in journal_recovery

writer_source = Path("src/tab/SampleJournalWriter.cpp").read_text(encoding="utf-8")
for required in (
    "std::thread(&SampleJournalWriter::run, this)",
    "m_queue.size() >= m_capacity",
    "m_queue.push_back(std::move(pending))",
    "pending.jsonObject = boundedRecord.toObject()",
    "m_pendingBytes += charge",
    "m_pendingBytes -= record.byteCharge",
    "boundedCopy(QJsonValue(record)",
    "pending.isJsonObject = true",
    "m_changed.wait(lock",
    "file.write(line)",
    "syncParentDirectory(m_path, error)",
    "::fsync(directoryFd)",
    "flushDurably(file, error)",
    "pendingSinceSync >= 8",
    "::fsync(file.handle())",
):
    if required not in writer_source:
        raise SystemExit(f"Missing background journal writer invariant: {required}")

if 'addDebugMessage(QString("HX711: RAW=' in source:
    raise SystemExit("Per-sample debug logging must not run in the acquisition hot path")

# The raw-data table is a presentation surface, not an acquisition sink.
# Batch its widget mutations to at most 10 Hz and flush the visible tail at stop;
# the full recorded sample stream remains independent of this lossy UI view.
sample_start = source.index("void MeasurementTab::readSingleSample(")
sample_end = source.index("void MeasurementTab::updateRawTableBatch(", sample_start)
sample_body = source[sample_start:sample_end]
if "m_rawTable->insertRow" in sample_body or "m_rawTable->scrollToBottom" in sample_body:
    raise SystemExit("Per-sample raw table widget mutations remain in readSingleSample")
batch_start = source.index("void MeasurementTab::updateRawTableBatch(")
batch_end = source.index("void MeasurementTab::updateLiveDisplay(", batch_start)
batch_body = source[batch_start:batch_end]
for required in (
    "elapsedMs - m_lastRawTableRefreshMs < 100",
    "m_rawTable->setUpdatesEnabled(false)",
    "m_rawTable->setUpdatesEnabled(true)",
    "m_rawTableLastSequence = totalSamples",
    "m_rawTable->scrollToBottom()",
    "while (m_rawTable->rowCount() > 100)",
):
    if required not in batch_body:
        raise SystemExit(f"Missing batched raw-table invariant: {required}")
if "updateRawTableBatch(true);" not in source:
    raise SystemExit("Stopping a measurement must flush pending raw-table presentation samples")
if "quint64 m_rawTableLastSequence{0};" not in header:
    raise SystemExit("Raw-table presentation sequence must be tracked independently")



# Sensor-to-game control is a state input, so the GUI mailbox must coalesce
# stale values instead of replaying a long FIFO backlog.
game_source = Path("src/gui/MainWindow.cpp").read_text(encoding="utf-8")
game_header = Path("include/gui/MainWindow.hpp").read_text(encoding="utf-8")
training_source = Path("src/tab/TrainingTab.cpp").read_text(encoding="utf-8")
for required in (
    "m_pendingGameSensorInput = value",
    "m_gameSensorInputAvailable = true",
    "const bool queued = QMetaObject::invokeMethod",
    "m_gameInputDrainScheduled = false",
    "forwardSensorToGame(latestValue, latestArrivalNs, latestValid)",
):
    if required not in game_source:
        raise SystemExit(f"Missing low-latency game input invariant: {required}")
if "std::deque<double> m_gameSensorInputQueue" in game_header:
    raise SystemExit("MainWindow must not replay stale game-control samples from a FIFO queue")
if "MaximumQueuedInputs" in game_source or "scheduleAgain" in game_source:
    raise SystemExit("Game control must not drain a stale multi-batch input backlog")

# Failed Qt event scheduling must release the scheduled flag and account for
# the discarded UI backlog, both on initial enqueue and on batch rescheduling.
# MeasurementTab still has two checked invokeMethod scheduling sites.
if source.count("const bool queued = QMetaObject::invokeMethod") < 2:
    raise SystemExit("MeasurementTab: initial and follow-up drain scheduling must check invokeMethod")
if source.count("m_measurementQueue.clear();") < 2:
    raise SystemExit("MeasurementTab: failed scheduling must clear stranded UI backlog")
if source.count("m_measurementDrainScheduled = false;") < 2:
    raise SystemExit("MeasurementTab: failed scheduling must release the drain flag")

# GUI queues are deliberately short: at 80 SPS, 64 frames cap stale
# presentation backlog at 800 ms. The durable journal remains lossless.
if "MaximumQueuedSamples = 64" not in source:
    raise SystemExit("MeasurementTab GUI backlog must be capped at 64 samples")
if "MaximumQueuedSamples = 64" not in training_source:
    raise SystemExit("TrainingTab GUI backlog must be capped at 64 samples")
if "m_measurementQueue.clear();" not in source[source.index("void MeasurementTab::enqueueMeasurementSample("):]:
    raise SystemExit("MeasurementTab overload must discard stale frames to preserve freshness")

# TrainingTab retains bounded FIFO batches so Qt can service other events.
training_drain_start = training_source.index("void TrainingTab::drainMeasurementSamples(")
training_drain_end = training_source.index("void TrainingTab::scheduleLiveUiRefresh(", training_drain_start)
training_drain = training_source[training_drain_start:training_drain_end]
if "constexpr std::size_t MaximumBatch = 16;" not in training_drain:
    raise SystemExit("TrainingTab must keep GUI analysis batches bounded")
if "scheduleAgain" not in training_drain or "QMetaObject::invokeMethod" not in training_drain:
    raise SystemExit("TrainingTab must reschedule remaining FIFO work without dropping it")

# The detector and game consume fresh samples. Only UI refreshes are coalesced.
for required in (
    "m_repetitionDetector.process(sample.deviceTimestampMs, force, true, repetition)",
    "m_liveUiTimer->setInterval(8)",
    "m_liveUiTimer->setTimerType(Qt::PreciseTimer)",
    "sample.ingestMonotonicNs",
    "Opóźnienie ingest→GUI treningu [ms]: p50=%1, p95=%2, p99=%3",
    "void TrainingTab::scheduleLiveUiRefresh()",
    "void TrainingTab::refreshLiveUi()",
    "m_progressWidget->setCurrentForce(force, m_lastForceSampleNs)",
    "m_lblCurrentForce->setText(QString(\"%1 N\").arg(force, 0, 'f', 2));",
    "m_currentGame->handleTimedInput(gameInput, sample.ingestMonotonicNs)",
):
    if required not in training_source:
        raise SystemExit(f"Missing low-latency training invariant: {required}")
if "QTimer* m_liveUiTimer{nullptr};" not in training_header:
    raise SystemExit("TrainingTab live UI timer state is missing")


# The analysis FIFO is independent of the UI timer.

drain_start = training_source.index("void TrainingTab::drainMeasurementSamples(")
drain_end = training_source.index("void TrainingTab::scheduleLiveUiRefresh(", drain_start)
drain_body = training_source[drain_start:drain_end]
if "MaximumBatch = 16" not in drain_body or "scheduleAgain" not in drain_body:
    raise SystemExit("Training analysis must preserve bounded FIFO batches")
for required in (
    "m_repetitionDetector.process(sample.deviceTimestampMs, force, true, repetition)",
    "m_liveUiTimer->setInterval(8)",
    "m_liveUiTimer->setTimerType(Qt::PreciseTimer)",
    "void TrainingTab::scheduleLiveUiRefresh()",
    "void TrainingTab::refreshLiveUi()",
    "m_lblCurrentForce->setText(QString(\"%1 N\").arg(force, 0, 'f', 2));",
    "m_currentGame->handleTimedInput(gameInput, sample.ingestMonotonicNs)",
):
    if required not in training_source:
        raise SystemExit(f"Missing latest-value training invariant: {required}")
if "QTimer* m_liveUiTimer{nullptr};" not in training_header:
    raise SystemExit("Training live refresh timer declaration missing")

# ForcePlotWidget must keep the visible-window trace in O(1)-amortized append
# and expiry time; per-sample full-window scans and QVector front shifts add lag.
plot_header = header
plot_source = source
for required in (
    "std::deque<double> m_forces",
    "std::deque<double> m_times",
    "std::deque<std::pair<double, double>> m_maxCandidates",
    "std::deque<std::pair<double, double>> m_minCandidates",
    "m_maxCandidates.emplace_back(time, force)",
    "m_minCandidates.emplace_back(time, force)",
):
    if required not in plot_header and required not in plot_source:
        raise SystemExit(f"Missing constant-time live plot invariant: {required}")
add_sample_start = plot_source.index("void ForcePlotWidget::addSample")
add_sample_end = plot_source.index("void ForcePlotWidget::clearData", add_sample_start)
add_sample_body = plot_source[add_sample_start:add_sample_end]
if "removeFirst()" in add_sample_body or "for (double sample : m_forces)" in add_sample_body:
    raise SystemExit("ForcePlotWidget must not shift or rescan the full visible trace per sample")


# Journal queue admission precedes publication to the lossy GUI queue; fsync is batched.
engine_source = Path("src/measurement/MeasurementEngine.cpp").read_text(encoding="utf-8")
journal_writer_source = Path("src/tab/SampleJournalWriter.cpp").read_text(encoding="utf-8")
for required in (
    "m_measurementEngine->setCommitHook",
    "m_measurementEngine->setCommitHook({})",
    "m_journalAdmission.store(true",
    "m_journalAdmission.store(false",
    "m_measurementSessionGeneration.fetch_add(1",
    "sessionGeneration != m_measurementSessionGeneration.load",
    "m_sampleJournalWriter.appendJson(record)",
    "m_journalNextSequence.store(sequence + 1",
    "bool MeasurementTab::restoreSampleJournalIntoSession()",
    "expectedSequence != m_journalNextSequence.load",
    "if (m_isMeasuring)",
    "if (m_sampleJournalFailed)",
    "QFile::remove(m_sampleJournalPath)",
):
    if required not in source:
        raise SystemExit(f"Missing durable acquisition commit invariant: {required}")
# The ingest gate serializes writer invocation and replacement, while the
# state mutex is released for potentially blocking persistence. Do not force
# the former copy-per-sample hook representation: it resets stateful writers.
for required in (
    "std::unique_lock<std::mutex> ingestLock(m_ingestMutex)",
    "m_commitHook.swap(hook)",
    "if (m_commitHook) {",
    "CommitScope scope(this)",
    "committed = m_commitHook(sample)",
):
    if required not in engine_source:
        raise SystemExit(f"Missing serialized out-of-lock commit invariant: {required}")
ingest_start = engine_source.index("bool MeasurementEngine::ingest(const MeasurementInput& input, MeasurementSample& output)")
sequence_gate = engine_source.index("std::unique_lock<std::mutex> ingestLock(m_ingestMutex)", ingest_start)
sequence_lock = engine_source.index("std::lock_guard<std::mutex> lock(m_mutex)", sequence_gate)
sequence_read = engine_source.index("sample.sequence = m_nextSequence", sequence_lock)
state_unlock = engine_source.index("\n    }\n\n    if (m_commitHook)", sequence_read)
hook_start = engine_source.index("if (m_commitHook)", state_unlock)
hook_call = engine_source.index("committed = m_commitHook(sample)", hook_start)
history_lock = engine_source.index("std::lock_guard<std::mutex> lock(m_mutex)", hook_call)
history_start = engine_source.index("m_history.push_back(sample)", history_lock)
if not (sequence_gate < sequence_lock < sequence_read < state_unlock <
        hook_start < hook_call < history_lock < history_start):
    raise SystemExit("Commit hook must run outside the state mutex and before history publication")
if "QJsonDocument(record.jsonObject).toJson(QJsonDocument::Compact)" not in journal_writer_source:
    raise SystemExit("Journal JSON serialization must run on the writer thread")

# The bounded presentation/analysis queue must never block the serial reader.
# The durable journal remains lossless; when the short GUI buffer saturates,
# stale queued frames are discarded and the detector is reset.
for required in (
    "bool m_measurementQueueAccepting{true}",
    "MaximumQueuedSamples = 64",
    "if (m_measurementQueue.size() >= MaximumQueuedSamples)",
    "m_droppedMeasurementSamples += static_cast<std::size_t>(discarded)",
    "m_measurementQueue.clear()",
    "m_totalDroppedMeasurementSamples += discarded",
    "m_measurementQueueAccepting = false",
):
    if required not in source and required not in header:
        raise SystemExit(f"Missing bounded analysis-queue invariant: {required}")
enqueue_start = source.index("void MeasurementTab::enqueueMeasurementSample(")
enqueue_end = source.index("void MeasurementTab::drainMeasurementSamples(", enqueue_start)
enqueue_body = source[enqueue_start:enqueue_end]
if "m_measurementQueueSpaceAvailable.wait" in enqueue_body:
    raise SystemExit("GUI presentation backlog must not block durable acquisition")
if "m_measurementQueue.push_back(sample)" not in enqueue_body:
    raise SystemExit("GUI queue must retain ordered samples while capacity is available")
destructor_start = source.index("MeasurementTab::~MeasurementTab()")
destructor_end = source.index("void MeasurementTab::ensureCurrentSeriesInitialized", destructor_start)
destructor_body = source[destructor_start:destructor_end]
if destructor_body.index("m_measurementEngine->setCommitHook({})") > destructor_body.index("closeSampleJournal()"):
    raise SystemExit("Teardown must disable and synchronize commit hook before closing journal")

# Acquisition runs at 80 SPS; the plot uses a separate 120 Hz interpolated presentation clock.
# Training labels/game input consume each real sample; Qt coalesces paint events.
training_source = Path("src/tab/TrainingTab.cpp").read_text(encoding="utf-8")
game_engine_source = Path("src/games/GameEngine.cpp").read_text(encoding="utf-8")
sample_handler = training_source.split("void TrainingTab::onMeasurementSample(", 1)[1].split("void TrainingTab::onGameEnded(", 1)[0]
if "m_currentGame->handleTimedInput(gameInput, sample.ingestMonotonicNs);" not in sample_handler:
    raise SystemExit("Training must forward every acquired sample to the active game")
if "m_lblCurrentForce->setText(QString(\"%1 N\").arg(force, 0, 'f', 2));" not in training_source:
    raise SystemExit("Training force display must consume the newest acquired sample")
# BF-096: attempted repetitions advance the cursor; only validated records
# contribute to the displayed measurement count and aggregates.
rep_start = training_source.index("void TrainingTab::onRepetitionDetected(")
rep_end = training_source.index("void TrainingTab::finishCurrentSeries()", rep_start)
rep_body = training_source[rep_start:rep_end]
stats_start = training_source.index("void TrainingTab::calculateExerciseStats()")
stats_end = training_source.index("void TrainingTab::startRestTimer()", stats_start)
stats_body = training_source[stats_start:stats_end]
if ("stats.repetitions.append(record);" not in rep_body
        or "calculateExerciseStats();" not in rep_body
        or rep_body.index("stats.repetitions.append(record);") > rep_body.index("calculateExerciseStats();")
        or "summarizeSeries(all, target)" not in stats_body
        or "stats.completedReps = static_cast<int>(summary.repetitionCount);" not in stats_body):
    raise SystemExit("Training must retain attempted records and count only validated repetitions")
if "++m_currentRepIndex;" not in training_source or "finishCurrentSeries();" not in training_source:
    raise SystemExit("Training must advance the repetition cursor and finish a series at its configured target")
if "stats.completedSeries = stats.series.size();" not in training_source:
    raise SystemExit("Completed series count must derive from stored series summaries")
if "m_currentSeriesIndex = nextSeriesIndex;" not in training_source or "updateProgressWidgets();" not in training_source:
    raise SystemExit("Training progress must refresh after each series transition")
if "m_repaintTimer.setInterval(8);" not in source:
    raise SystemExit("Measurement force plot repaint must target approximately 120 Hz")
if "constexpr double displayStepSeconds = 1.0 / 120.0;" not in source:
    raise SystemExit("Measurement force plot must interpolate on a 120 Hz display grid")
if "Fritsch-Carlson limiter" not in source or "qBound(qMin(y0, y1), value, qMax(y0, y1))" not in source:
    raise SystemExit("Measurement plot must use bounded shape-preserving interpolation")
if "m_lastSampleArrival.elapsed() > 250" not in source:
    raise SystemExit("120 Hz repaint timer must stop after the sensor stream becomes idle")
# Hidden plot pages must retain acquisition but suspend the presentation timer.
schedule_start = source.index("void ForcePlotWidget::scheduleRepaint()")
hide_start = source.index("void ForcePlotWidget::hideEvent(", schedule_start)
show_start = source.index("void ForcePlotWidget::showEvent(", hide_start)
unit_start = source.index("void ForcePlotWidget::setUnit(", show_start)
assert "isVisible() && !m_repaintTimer.isActive()" in source[schedule_start:hide_start]
assert "m_repaintTimer.stop();" in source[hide_start:show_start]
assert "update();" in source[show_start:unit_start]
assert "m_lastSampleArrival.elapsed() <= 250" in source[show_start:unit_start]
assert "scheduleRepaint();" in source[show_start:unit_start]
assert "!isVisible() || !m_lastSampleArrival.isValid()" in source
assert "isVisible()" not in source[add_sample_start:add_sample_end]
if "m_repaintTimer.setTimerType(Qt::PreciseTimer);" not in source:
    raise SystemExit("Measurement force plot must use precise timer scheduling")
if "Qt::PreciseTimer" not in game_engine_source:
    raise SystemExit("Game frame timer must use precise scheduling")
if "QPainterPath tracePath;" not in source or "QPointF point(x, y);" not in source:
    raise SystemExit("Measurement trace must retain subpixel coordinates for smooth rendering")
if "path.lineTo(point);" not in source or "appendAt(time, interpolate(segment, time), tracePath, started)" not in source:
    raise SystemExit("Measurement trace must render the interpolated 120 Hz points")
if "m_forcePlot->addSample(forceValue, currentTime)" not in source:
    raise SystemExit("Measurement plot must receive every acquired sample")
if "m_progressWidget->setCurrentForce(force, m_lastForceSampleNs);" not in training_source:
    raise SystemExit("Training live force trace must receive the latest acquired sample")
training_header = Path("include/tab/TrainingTab.hpp").read_text(encoding="utf-8")
if "std::deque<ForceTracePoint> m_forceHistory" not in training_header or "MaximumTraceSamples = 600" not in training_source:
    raise SystemExit("Training live trace must retain a bounded timestamped 7.5-second window")
if "QPainterPath trace;" not in training_source or "Qt::RoundJoin" not in training_source:
    raise SystemExit("Training live trace must use antialiased rounded vector rendering")
if "trace.cubicTo(control1, control2, p2);" not in training_source:
    raise SystemExit("Training live trace must use shape-preserving cubic interpolation")
if "LiveUiIntervalMs" in training_source:
    raise SystemExit("Training must not drop real sensor samples using a host-clock UI throttle")

# BF-079: one timer tick may persist at most one checkpoint.
tick_start = training_source.index("void TrainingTab::onTimerTick()")
tick_end = training_source.index("void TrainingTab::updateSessionClocks()", tick_start)
tick = training_source[tick_start:tick_end]
if tick.count("saveExecutionCheckpoint()") != 1:
    raise SystemExit("BF-079: periodic training tick contains duplicate checkpoint writes")
if "m_sessionTime % 5 == 0" not in tick or "!m_stateMachine.paused()" not in tick:
    raise SystemExit("Active and paused periodic checkpoint policies must both remain represented")

print("Measurement, training and game realtime dispatch regression passed")

# Measurement analysis must process every sample in order. Only the
# presentation-facing controls are coalesced to the newest value.
sample_start = source.index("void MeasurementTab::readSingleSample(")
sample_end = source.index("void MeasurementTab::updateRawTableBatch(", sample_start)
sample_body = source[sample_start:sample_end]
if "m_recordedSamples.append(recorded)" not in sample_body:
    raise SystemExit("Full measurement samples must still be retained")
if "m_repetitionDetector.process(deviceTimestampMs, forceValue, true, repetition)" not in sample_body:
    raise SystemExit("Every acquired sample must reach repetition analysis")
if "m_forcePlot->addSample(forceValue, currentTime)" not in sample_body:
    raise SystemExit("The live plot must retain every real sensor sample")
if "updateLiveDisplay(forceValue)" not in sample_body:
    raise SystemExit("The latest sample must update the live numeric display")
if "updateRawTableBatch()" not in sample_body:
    raise SystemExit("The raw table must use its bounded batch update")


# Every-frame status callbacks must not flood the GUI event queue.
debug_source = Path("src/tab/DebugTab.cpp").read_text(encoding="utf-8")
debug_header = Path("include/tab/DebugTab.hpp").read_text(encoding="utf-8")
if "QMetaObject::invokeMethod(this, [this, data]" in debug_source:
    raise SystemExit("DebugTab still queues one GUI event per sensor frame")
if "m_pendingSensorData = data" not in debug_source:
    raise SystemExit("DebugTab latest sensor snapshot missing")
if "m_sensorUiTimer->setInterval(100)" not in debug_source:
    raise SystemExit("DebugTab status refresh must be bounded to 10 Hz")
if "m_sensorSnapshotMutex" not in debug_header:
    raise SystemExit("DebugTab latest sensor snapshot must be synchronized")

# Serial acquisition is continuous (not one DATA request per sample), and the
# Nano firmware configures the HX711 RATE input for its physical 80 SPS mode.
serial_source = Path("src/sensor/SerialCommunication.cpp").read_text(encoding="utf-8")
serial_test = Path("tests/serial_pty_regression.cpp").read_text(encoding="utf-8")
firmware = Path("hx711_advanced.ino").read_text(encoding="utf-8")
async_start = serial_source.index("void SerialCommunication::startAsyncReading()")
async_end = serial_source.index("void SerialCommunication::stopAsyncReading()", async_start)
async_body = serial_source[async_start:async_end]
if '"CONT\\n"' not in async_body or "streamParser.feed(buffer" not in async_body:
    raise SystemExit("Async serial acquisition must enable and parse the persistent continuous stream")
if "readDataBatch(100)" in async_body:
    raise SystemExit("Async acquisition must not poll DATA at 10 Hz")
if '"CONT\\n"' not in serial_test or "callbackCount.load" not in serial_test:
    raise SystemExit("PTY regression must verify multiple continuous frames")
for required in (
    "#define HX711_RATE_PIN A0",
    "digitalWrite(HX711_RATE_PIN, HIGH)",
    "#define HX711_THREAD_INTERVAL 1",
):
    if required not in firmware:
        raise SystemExit(f"HX711 firmware missing 80 SPS configuration: {required}")

detector_header = Path("include/training/RepetitionDetector.hpp").read_text(encoding="utf-8")
detector_test = Path("tests/repetition_detector_regression.cpp").read_text(encoding="utf-8")
if "minimumDurationMs{120}" not in detector_header or "maximumSampleGapMs{100}" not in detector_header:
    raise SystemExit("Repetition detector defaults must be tuned for the 80 SPS stream")
if "fastRepetitions.size() == 3" not in detector_test:
    raise SystemExit("Repetition detector must be regression-tested with three 80 SPS tubing cycles")

# BF-080: time coordinates come from the acquisition ingress clock, not the
# index of coalesced GUI samples. Preserve the existing bounded trace.
assert "m_progressWidget->setCurrentForce(force, m_lastForceSampleNs);" in training_source
assert "std::deque<ForceTracePoint> m_forceHistory" in training_header
assert "TraceWindowNs" in training_source
assert "traceTimeFraction" in training_source
assert "static_cast<double>(index) / denominator" not in training_source
# BF-081: magnitude is explicit; polarity itself is a hardware contract.
assert "Moduł siły" in training_source
assert "Siła ze znakiem" in training_source
assert 'state.insert("force_quantity", QStringLiteral("force_magnitude_n"));' in training_source
assert 'QStringLiteral("force_magnitude_n")' in training_source


# Do not open a file chooser for an import that cannot replace the current
# session. Keep the underlying import guards for direct calls and dialog races.
for handler, next_handler, importer in (
    ("onLoadData", "void MeasurementTab::onSaveMeasurementJSON", "importFromCSV"),
    ("onLoadMeasurementJSON", "bool MeasurementTab::exportToCSV", "importFromJSON"),
):
    body = source[source.index("void MeasurementTab::" + handler + "()"):
                  source.index(next_handler)]
    assert body.index("if (m_isMeasuring)") < body.index("if (hasSessionContent())") < body.index("QFileDialog::getOpenFileName")
    assert body.index("patient != m_patientId") < body.index(importer + "(filename)")


# Direct JSON import must reject a populated session before reading the file;
# the patient identity and structural validation must precede any mutation.
json_import = source[source.index("bool MeasurementTab::importFromJSON("):
                     source.index("void MeasurementTab::showCurrentMeasurementData()")]
assert json_import.index("if (m_isMeasuring)") < json_import.index("if (hasSessionContent())") < json_import.index("QFile file(filename)")
assert json_import.index("deserializeSessionFromJSON(jsonContent)") < json_import.index("if (session.sessionId.isEmpty())") < json_import.index("session.patientId != m_patientId") < json_import.index("m_patientSessions.append(session);")
assert "if (!session.sessionId.isEmpty())" not in json_import


# Archived JSON decoding is a read-only traversal. Avoid mutable Qt JSON
# lookups and copying completed repetition vectors into the session.
decode = source[source.index("MeasurementTab::deserializeSessionFromJSON("):
                source.index("// Metody SerialCommunication - implementacja")]
for required in (
    "const QJsonDocument doc =",
    "const QJsonObject root =",
    "const QJsonArray seriesArray =",
    "const QJsonObject seriesObj =",
    "const QJsonArray repsArray =",
    "const QJsonObject repObj =",
    "session.samples.reserve(samplesArray.size());",
    "session.series.reserve(seriesArray.size());",
    "series.reps.reserve(repsArray.size());",
    "session.samples.append(std::move(sample));",
    "series.reps.append(std::move(rep));",
    "session.series.append(std::move(series));",
):
    assert required in decode, required


# All archive readers pass UTF-8 bytes directly to the decoder.
assert source.count("measurementjson::readArchiveJson(file, jsonContent)") == 2
assert "deserializeSessionFromJSON(const QByteArray& json, bool includeSamples)" in source
assert "QJsonDocument::fromJson(json)" in decode
assert "json.toUtf8()" not in decode


# A patient transition must clear previous history even without a new archive.
patient_switch = source[source.index("void MeasurementTab::setPatientId("):
                        source.index("void MeasurementTab::onPatientChanged(")]
assert patient_switch.index("m_patientId = id;") < patient_switch.index("m_patientSessions.clear();") < patient_switch.index("updateTrendsView();")
patient_change = source[source.index("void MeasurementTab::onPatientChanged("):
                        source.index("void MeasurementTab::loadAllHistoricalMeasurements()")]
assert patient_change.count("loadPatientTrends();") == 1
assert "loadAllHistoricalMeasurements();" not in patient_change
history_load = source[source.index("void MeasurementTab::loadAllHistoricalMeasurements()"):
                      source.index("void MeasurementTab::setTargetForce(")]
assert history_load.index("measurementjson::admitHistorySession(") < history_load.index("m_patientSessions.append(std::move(session));") < history_load.index("recoverSampleJournals(dataDir);")
trends_load = source[source.index("void MeasurementTab::loadPatientTrends()"):
                     source.index("void MeasurementTab::onShowTrends()")]
assert trends_load.count("loadAllHistoricalMeasurements();") == 1
assert "readArchiveJson" not in trends_load
assert trends_load.index("loadAllHistoricalMeasurements();") < trends_load.rindex("updateTrendsView();")
# Refreshing patient history must not interrupt selection with a modal dialog.
assert "QMessageBox::" not in trends_load
trends_view = source[source.index("void MeasurementTab::updateTrendsView()"):
                     source.index("QByteArray MeasurementTab::serializeSessionToJSON(")]
assert trends_view.index("delete item->widget();") < trends_view.index("if (m_patientSessions.isEmpty()) return;") < trends_view.index("new QTableWidget")
assert 'tr("Wybierz kartotekę pacjenta, aby wyświetlić trendy.")' in trends_view
assert 'tr("Brak zapisanych sesji pomiarowych dla tego pacjenta.")' in trends_view
assert "lblInfo->setTextFormat(Qt::PlainText);" in trends_view
# Derived archive summaries are read-only and have accessible labels.
assert 'trendsTable->setObjectName(QStringLiteral("measurementTrendsTable"));' in trends_view
assert "trendsTable->setEditTriggers(QAbstractItemView::NoEditTriggers);" in trends_view
assert "trendsTable->setAccessibleName(" in trends_view
assert "trendsTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);" in trends_view
assert "trendsTable->horizontalHeader()->setResizeContentsPrecision(100);" in trends_view
assert "trendsTable->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);" in trends_view
assert trends_view.index("++row;") < trends_view.index("trendsTable->resizeColumnsToContents();") < trends_view.index("layout->addWidget(trendsTable);")
assert "trendsPlot->setAccessibleName(" in trends_view
assert trends_view.index("if (seriesCount == 0)") < trends_view.index("new QTableWidget")
assert 'tr("Zapisane sesje nie zawierają serii pomiarowych.")' in trends_view



# The historical graph uses series rows, supports singleton and zero-valued
# histories, and never divides by zero or connects across missing samples.
trend_plot = source[source.index("void TrendsPlotWidget::setData("):
                    source.index("ForcePlotWidget::ForcePlotWidget(")]
assert 'm_minForce = 0.0;' in trend_plot
assert 'if (!std::isfinite(force)) continue;' in trend_plot
assert 'if (m_maxForce == m_minForce) m_maxForce = 1.0;' in trend_plot
assert 'const double scale = qMax(std::abs(m_minForce), std::abs(m_maxForce));' in trend_plot
assert 'count == 1 ? 0.5' in trend_plot
assert 'i < values.size() && std::isfinite(values.at(i))' in trend_plot
# Cached projections must still connect only adjacent finite samples.
# Check the complete state transition, including cache invalidation at gaps.
segment_loop = trend_plot[trend_plot.index("QPointF previousPoint;"):
                          trend_plot.index("painter.setPen(Qt::NoPen);", trend_plot.index("QPointF previousPoint;"))]
expected_transitions = (
    "QPointF previousPoint;",
    "bool havePreviousPoint = false;",
    "bool previousValid = valid(0);",
    "for (int i = 1; i < count && i < values.size(); ++i) {",
    "const bool currentValid = valid(i);",
    "if (previousValid && currentValid) {",
    "if (!havePreviousPoint) previousPoint = point(i - 1);",
    "const QPointF currentPoint = point(i);",
    "painter.drawLine(previousPoint, currentPoint);",
    "previousPoint = currentPoint;",
    "havePreviousPoint = true;",
    "} else {",
    "havePreviousPoint = false;",
    "}",
    "previousValid = currentValid;",
    "}",
)
assert segment_loop.split() == " ".join(expected_transitions).split(), (
    "Trend segments must reuse endpoints only within adjacent finite samples"
)
assert 'painter.drawEllipse(point(i), 3.5, 3.5);' in trend_plot
assert 'painter.drawRect(QRectF(p.x() - 3.0, p.y() - 3.0, 6.0, 6.0));' in trend_plot
assert 'tr("Kolejne serie (według tabeli)")' in trend_plot
assert 'tr("Średni szczyt [N]")' in trend_plot
assert 'tr("Maksymalny szczyt [N]")' in trend_plot
assert 'tr("Brak wartości do wyświetlenia")' in trend_plot

# Trend table and plot must use the same series traversal and maxima.
# Count rows once without repeating the clinical-statistic presentation scan.
assert trends_view.count("for (const auto& series : session.series)") == 1
assert trends_view.count("if (rep.peakForce > maxPeak) maxPeak = rep.peakForce;") == 1
assert "trendsTable->insertRow(" not in trends_view
assert trends_view.index("trendsTable->setRowCount(seriesCount);") < trends_view.index("trendsTable->setItem(row, 0,")
for name in ("dates", "avgForces", "maxForces"):
    assert name + ".reserve(seriesCount);" in trends_view
assert trends_view.index("trendsTable->setItem(row, 3,") < trends_view.index("maxForces.append(maxPeak);") < trends_view.index("++row;")
assert trends_view.index("dates.append(row);") < trends_view.index("++row;") < trends_view.index("trendsPlot->setData(dates, avgForces, maxForces);")


# Read-only presentation and imported elapsed time must not detach the shared sample buffer.
assert "m_recordedSamples.at(static_cast<int>(index))" in source
assert "m_recordedSamples[static_cast<int>(index)]" not in source
assert "m_recordedSamples.constLast().elapsedTimeSeconds" in json_import
assert "m_recordedSamples.last().elapsedTimeSeconds" not in json_import


# The live plot names the measurement unit even without acquired samples.
force_paint = source[source.index("void ForcePlotWidget::paintEvent("):
                     source.index("MeasurementTab::MeasurementTab(")]
assert 'case ForceUnit::Kilograms: return "kgf";' in source
assert 'tr("Odczyt surowy [ADC]")' in force_paint
assert 'tr("Siła [%1]").arg(getUnitLabel())' in force_paint
assert 'tr("Brak próbek")' in force_paint
assert force_paint.index('const QString axisTitle') < force_paint.index('if (m_forces.empty())')
assert force_paint.count('tr("Czas [s]")') == 1
assert 'painter.fontMetrics().height() + 4' in force_paint
assert 'const int tickSteps = ' in force_paint
assert 'i <= tickSteps' in force_paint

# Reuse the already drawn trace for the area fill without copying it.
trace_fill = force_paint[force_paint.index("if (sampleCount >= 2 && !tracePath.isEmpty())"):]
assert "QPainterPath fillPath = tracePath;" not in trace_fill
assert trace_fill.count("painter.drawPath(tracePath);") == 2
assert trace_fill.index("painter.drawPath(tracePath);") < trace_fill.index("tracePath.lineTo(QPointF(margin + plotWidth, zeroY));")
assert trace_fill.index("tracePath.closeSubpath();") < trace_fill.index("painter.setPen(Qt::NoPen);")
assert trace_fill.index("painter.setPen(Qt::NoPen);") < trace_fill.rindex("painter.drawPath(tracePath);")

assert 'new QLabel(tr("Aktualny odczyt: —"), this)' in source
assert 'm_lblCurrentForce->setText(tr("Aktualny odczyt: —"));' in source
assert '"Aktualna siła: 0.0 N"' not in source
assert 'case ForceUnit::Kilograms: unitLabel = "kg";' not in source

# Name each measurement file control before it opens its own keyboard menu.
file_controls = source[source.index("m_btnFileSave = new QToolButton"):
                       source.index('m_btnReset = new QPushButton("RESET SESJI"')]
for control, popup, name in (
    ("m_btnFileSave", "saveMenu", "Zapisz lub eksportuj pomiary"),
    ("m_btnFileLoad", "loadMenu", "Wczytaj plik pomiarów"),
):
    block = file_controls.split(f"{control} = new QToolButton", 1)[1]
    block = block.split(f"{control}->setMenu({popup});", 1)[0]
    assert f'{control}->setAccessibleName(tr("{name}"));' in block
    assert f"{control}->setPopupMode(QToolButton::InstantPopup);" in block
