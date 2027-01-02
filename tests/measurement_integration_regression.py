#!/usr/bin/env python3
"""Cross-module integration checks for patient routing and device timestamps."""
from pathlib import Path
import re

main_window = Path("src/gui/MainWindow.cpp").read_text(encoding="utf-8")
patient_tab = Path("src/tab/PatientTab.cpp").read_text(encoding="utf-8")
measurement_tab = Path("src/tab/MeasurementTab.cpp").read_text(encoding="utf-8")
serial_header = Path("include/sensor/SerialCommunication.hpp").read_text(encoding="utf-8")
serial_source = Path("src/sensor/SerialCommunication.cpp").read_text(encoding="utf-8")
adapter = Path("src/sensor/MeasurementSerialAdapter.cpp").read_text(encoding="utf-8")
engine_header = Path("include/measurement/MeasurementEngine.hpp").read_text(encoding="utf-8")
engine_source = Path("src/measurement/MeasurementEngine.cpp").read_text(encoding="utf-8")

patient_signal = "connect(m_patientTab, &tab::PatientTab::currentPatientChanged"
if main_window.count(patient_signal) < 2:
    raise SystemExit("Patient changes must reach both TrainingTab and MeasurementTab")
if "&tab::MeasurementTab::onPatientChanged" not in main_window:
    raise SystemExit("MeasurementTab is not receiving the selected patient context")
if "emit currentPatientChanged(m_currentPatientPesel, m_currentPatientDataPath)" not in patient_tab:
    raise SystemExit("PatientTab must publish the selected patient's ID and data path")
if "setPatientId(pesel);" not in measurement_tab:
    raise SystemExit("MeasurementTab must apply the selected patient ID")

if "bool hasTimestamp;" not in serial_header or "hasTimestamp(false)" not in serial_header:
    raise SystemExit("SensorData must distinguish a missing timestamp from timestamp value zero")
if "sample.hasTimestamp = true;" not in serial_source or "fallback.hasTimestamp = true;" not in serial_source:
    raise SystemExit("Both binary batch frames and text fallback frames must mark an explicitly parsed timestamp")
# BF-029/035: device time and unit semantics share one HX711 conversion.
helper = Path("include/sensor/Hx711MeasurementInput.hpp").read_text(encoding="utf-8")
server_adapter = Path("src/sensor/AcquisitionSerialDeviceAdapter.cpp").read_text(encoding="utf-8")
if "input.hasTimestamp = data.hasTimestamp;" not in helper or \
        "input.deviceTimestampMs = data.hasTimestamp ? data.timestamp : 0;" not in helper:
    raise SystemExit("HX711 input must preserve device timestamp presence and value")
if "engineLocked->ingest(detail::makeHx711Input(data, sourceCopy, unitCopy))" not in adapter or \
        "m_engine->ingest(detail::makeHx711Input(data, m_source, m_unit))" not in adapter or \
        "acquisition->ingest(deviceId, detail::makeHx711Input(data, source, unit), output)" not in server_adapter:
    raise SystemExit("All HX711 ingest paths must share timestamp and unit conversion")
for source in (helper, adapter, server_adapter):
    if "input.hasTimestamp = true;" in source or "steady_clock::now()" in source:
        raise SystemExit("HX711 adapters must not fabricate device timestamps")
if "detail::canonicalizeHx711Unit(m_unit)" not in adapter or \
        "detail::canonicalizeHx711Unit(unit)" not in server_adapter or \
        "receiver->unit = std::move(unit);" not in server_adapter or \
        "receiver->source = std::move(source);" not in server_adapter:
    raise SystemExit("HX711 adapters must reject incompatible physical dimensions")
if "sample.ingestMonotonicNs" not in engine_source or "steady_clock::now()" not in engine_source:
    raise SystemExit("MeasurementEngine must retain independent host ingress time")
if "bool hasTimestamp{false};" not in engine_header:
    raise SystemExit("MeasurementInput must carry explicit timestamp validity")
if "else if (!input.hasTimestamp)" not in engine_source:
    raise SystemExit("MeasurementEngine must validate timestamp presence, not reserve uint32 zero")
if "deviceTimestampMs == 0" in measurement_tab:
    raise SystemExit("MeasurementTab must not treat a valid wrapped device timestamp as a reset signal")

# BF-184: even a single rejected sample must invalidate an in-flight TUI repetition.
tui = Path("src/tui/main.cpp").read_text(encoding="utf-8")
force_helper = Path("include/tui/LiveForcePresentation.hpp").read_text(encoding="utf-8")
if 'sample.unit != "kg"' not in force_helper or "!sample.isValid()" not in force_helper:
    raise SystemExit("TUI force conversion must reject invalid samples and unexpected units")
invalid_branch = tui[tui.index("if (!convertedForce)"):tui.index("++live.validSampleCount;")]
if "live.repetitionDetector.process(sample.deviceTimestampMs, 0.0, false, discarded);" not in invalid_branch:
    raise SystemExit("TUI must explicitly invalidate the detector before skipping a rejected sample")

# BF-181: capture attribution when acquisition/training begins, not when it saves.
for context in ("measurement", "session"):
    if f"live.{context}PatientId = live.selectedPatientId;" not in tui or \
            f"patientId = live.{context}PatientId;" not in tui:
        raise SystemExit("TUI must preserve the initial patient binding for " + context)
if "patientId = live.selectedPatientId;" in tui:
    raise SystemExit("TUI save must not rebind historical records to the current selection")
if tui.count("if (connected || live.trainingActive || live.sessionNeedsSave || !live.measurementSamples.isEmpty() || live.measurementDroppedCount != 0) break;") != 2:
    raise SystemExit("Both TUI selection directions must reject a change while data is pending")

# BF-179/180: failure must not clear, replace or redate unacknowledged samples.
save = tui[tui.index("void saveMeasurementSession("):tui.index("void saveTrainingSession(")]
request = save.index("apiClient.createResource")
ack = save.index("tui::acknowledgeMeasurementPrefix")
if "measurementStartedAt.clear()" in save[:request] or "measurementSamples = " in save:
    raise SystemExit("TUI must retain the pending measurement context before acknowledgement")
if not request < save.index("if (!saved)") < ack < save.index("measurementStartedAt.clear()"):
    raise SystemExit("TUI must acknowledge only a confirmed measurement prefix")

# BF-183: a bounded buffer must not silently report a complete record after overflow.
if "++live.measurementDroppedCount;" not in tui or '"dropped_sample_count"' not in save:
    raise SystemExit("TUI must account for dropped samples in the persisted record")
if 'droppedCount > 0 ? QStringLiteral("incomplete") : QStringLiteral("completed")' not in save:
    raise SystemExit("TUI must mark an overflowed archive incomplete")
if "live.measurementDroppedCount -= droppedCount;" not in save[ack:]:
    raise SystemExit("TUI must retain loss counts not yet acknowledged")
if "Najpierw zapisz poprzedni pomiar klawiszem D." not in tui:
    raise SystemExit("TUI must not merge new acquisitions with an unsaved previous one")

# BF-185: refresh is staged, stale selection cannot start a new acquisition,
# and row highlighting compares actual IDs rather than displayed text.
refresh = tui[tui.index("bool refreshPatientList("):tui.index("void saveMeasurementSession(")]
if "stagedIds.contains(id)" not in refresh or "summaries.swap(stagedSummaries)" not in refresh:
    raise SystemExit("TUI patient refresh must validate and replace atomically")
if "patientIds.indexOf(live.selectedPatientId)" not in tui or "if (selectedPatientIndex < 0) live.selectedPatientId.clear();" not in tui:
    raise SystemExit("TUI must clear a selection removed from the refreshed repository")
if "patientIds.at(static_cast<int>(i)) == selectedPatientId" not in tui or "summary.find(selectedPatientId" in tui:
    raise SystemExit("TUI must select patient rows by exact identifier")
if "!patientListReady && !live.selectedPatientId.isEmpty()" not in tui:
    raise SystemExit("A stale patient selection must not begin a new acquisition")

# BF-186: retries use the original UUID, prefix and timestamps and require
# the server to advertise the replay contract before sending the request.
if "if (live.pendingMeasurementPayload.isEmpty())" not in save or "payload = live.pendingMeasurementPayload;" not in save:
    raise SystemExit("TUI must freeze a measurement payload across attempts")
if "apiClient.supportsCreateReplay(&error)" not in save[:request]:
    raise SystemExit("TUI must negotiate safe create replay before submission")
if 'stored.value(QStringLiteral("id")) != payload.value(QStringLiteral("client_request_id"))' not in save[:ack]:
    raise SystemExit("TUI must verify the acknowledgement identity before discarding data")
if save.index("live.pendingMeasurementPayload = QJsonObject();") < ack:
    raise SystemExit("TUI must retain the replay key until acknowledgement")

# BF-182/186: a successful first POST is not a completed archive.
training_save = tui[tui.index("void saveTrainingSession("):tui.index("void drawText(")]
if "live.sessionServerId = serverSessionId;" not in training_save:
    raise SystemExit("TUI must preserve a confirmed session ID across result retries")
if not training_save.index("if (!resultSaved)") < training_save.index("live.sessionSaved = true;"):
    raise SystemExit("TUI must not mark a partial training archive complete")
if "if (serverSessionId.isEmpty())" not in training_save or '"client_request_id"), resultRequestId' not in training_save:
    raise SystemExit("TUI result retries must reuse stable record identities")
if "if (!live.trainingActive && !live.sessionNeedsSave)" not in tui:
    raise SystemExit("Pending training parameters must not be overwritten by a new plan")

# Ordinary quit may not silently discard a pending archive. Disconnect must
# terminate the active training before the sample source is removed.
quit_path = tui[tui.index("case 'q':"):tui.index("case 'x':")]
if not quit_path.index("stopTrainingForArchive(live);") < quit_path.index("serial.disconnect();") < quit_path.index("saveMeasurementSession(live, *apiClient);"):
    raise SystemExit("TUI quit must stop training and drain acquisition before saving")
if "exitPending = !live.measurementSamples.isEmpty()" not in quit_path or "live.sessionNeedsSave;" not in quit_path:
    raise SystemExit("TUI must check all pending archives before ordinary quit")
if "if (discardArmed)" not in tui or "return forcedExit ? EXIT_FAILURE : EXIT_SUCCESS;" not in tui:
    raise SystemExit("Explicit discard must be deliberate and return a non-success status")

# A runtime resize must block hidden navigation before dispatch, on either boundary.
input_dispatch = tui[tui.index("int key = getch();"):tui.index("switch (key)")]
assert "constexpr int kMinimumColumns = 72;" in tui
assert ("if (LINES < kMinimumRows || COLS < kMinimumColumns)" in input_dispatch
        and "if (key != 'q' && key != 'Q' && key != 27) key = ERR;" in input_dispatch), (
    "undersized terminal input must be guarded at dispatch for either dimension"
)

print("Patient routing and device timestamp integration regression passed")

# Horizontal keys belong to the opened module, not to the highlighted menu row.
horizontal_start = tui.index("case KEY_LEFT:")
horizontal_middle = tui.index("case KEY_RIGHT:", horizontal_start)
horizontal_end = tui.index("case 'a':", horizontal_middle)
for horizontal_key in (tui[horizontal_start:horizontal_middle], tui[horizontal_middle:horizontal_end]):
    for module in ("Patients", "Devices"):
        assert f"active == static_cast<std::size_t>(tui::Screen::{module})" in horizontal_key, (
            f"horizontal navigation must use the opened {module} module"
        )
    assert "selected == " not in horizontal_key, "highlighting a row does not open its horizontal actions"

# Reconnect must clear previous session's presentation before the new reader starts.
connect_path = tui[tui.index("if (serial.connect("):tui.index("case 'd':")]
for marker in ("live.hasSample = false;", "live.latest = {};", "live.recentForceN.clear();"):
    if marker not in connect_path or connect_path.index(marker) > connect_path.index("serial.startAsyncReading();"):
        raise SystemExit("TUI must isolate displayed samples between connections")
if "if (!serial.isConnected()) stopTrainingForArchive(live);" not in tui:
    raise SystemExit("TUI must stop active training after transport loss")
if "!tui::isCurrentSample(live.latest, connected, nowNs)" not in tui:
    raise SystemExit("TUI must not present stale force as a live measurement")

# Presentation state belongs to the selected patient, not the next selection.
selection_reset = tui[tui.index("void clearPatientPresentation("):tui.index("void stopTrainingForArchive(")]
for marker in ("live.recentForceN.clear();", "live.lastSeries = {};", "live.sessionRepetitions.clear();"):
    if marker not in selection_reset:
        raise SystemExit("TUI must clear previous patient presentation data")
if tui.count("if (nextId != live.selectedPatientId) clearPatientPresentation(live);") != 2:
    raise SystemExit("TUI must reset presentation in both selection directions")
if "if (selectedPatientIndex < 0 && !live.selectedPatientId.isEmpty()) clearPatientPresentation(live);" not in tui:
    raise SystemExit("TUI must reset presentation after patient removal")

# Small-terminal layout must not accept hidden destructive or session controls.
draw_path = tui[tui.index("void draw(std::size_t selected,"):tui.index("int main(")]
assert draw_path.index("if (LINES < kMinimumRows || COLS < kMinimumColumns)") < draw_path.index("drawModule(")
assert "if (key != 'q' && key != 'Q' && key != 27) key = ERR;" in tui
assert "constexpr int kMinimumRows = 25;" in tui
# Navigation changes the highlighted row, never the active module.
dispatch = tui[tui.index("switch (key)"):tui.index("case KEY_ENTER:")]
for key_name, offset in (("KEY_UP", -1), ("KEY_DOWN", 1)):
    branch = dispatch.split(f"case {key_name}:", 1)[1].split("case ", 1)[0]
    op = "+" if offset > 0 else "-"
    assert " ".join(branch.split()) == (
        f"selected = tui::TuiModel::clampSelection(static_cast<int>(selected) {op} 1); break;"
    ), "TUI vertical arrows must only move the highlight by one bounded row"
assert "case KEY_HOME: selected = 0; break;" in dispatch
assert "case KEY_END: selected = tui::TuiModel::screenCount() - 1; break;" in dispatch


# Moving the highlighted menu row must not advertise actions for a module
# that has not been opened. The footer follows the same module as the panel.
assert "drawModule(screens[active].id," in draw_path, "render the opened module"
assert "tui::TuiModel::moduleHint(screens[active].id)" in draw_path, (
    "TUI shortcut hints must follow the opened module, not the highlighted row"
)

start_path = tui[tui.index("case 's':"):tui.index("case 'p':")]
assert start_path.index("else if (!currentForce(live, true))") < start_path.index("live.trainingActive = true;")

# Missing live input pauses the training; recovery requires explicit operator resume.
assert "live.trainingActive && !live.trainingPaused && !currentForce(live, true)" in tui
assert "if (live.trainingPaused && !currentForce(live, serial.isConnected()))" in tui

# Explicitly returning to an unassigned acquisition requires an unlocked context.
anonymous = tui[tui.index("case 'a':"):tui.index("case 'r':")]
assert anonymous.index("live.sessionNeedsSave") < anonymous.index("live.selectedPatientId.clear();")
assert "clearPatientPresentation(live);" in anonymous
assert "selectedPatientIndex = -1;" in anonymous

# Re-enumeration cannot silently switch the selected sensor to another path.
assert "const auto previousPort = selectedPort < ports.size() ? ports[selectedPort]" in tui
assert "selectedPort = found == ports.end() ? ports.size()" in tui
assert "!serial.isConnected() && selectedPort < ports.size()" in tui

# Curses keypad Enter, line feed, and carriage return must open the
# highlighted module through the same dispatch, regardless of terminal encoding.
assert tui.index("keypad(stdscr, TRUE);") < tui.index("switch (key)")
activation = tui[tui.index("switch (key)"):tui.index("case KEY_LEFT:")]
assert re.search(
    r"case\s+KEY_ENTER\s*:\s*case\s+10\s*:\s*case\s+13\s*:\s*"
    r"active\s*=\s*selected\s*;\s*break\s*;",
    activation,
), "all Enter encodings must activate the selected TUI module"

# BF-030: a patient switch invalidates the GUI cache and rejects older queued
# frames before they can feed preview, manual capture or the calibrated stream.
measurement_source = Path("src/tab/MeasurementTab.cpp").read_text(encoding="utf-8")
patient_switch = measurement_source.split("void MeasurementTab::setPatientId(", 1)[1].split("void MeasurementTab::onPatientChanged(", 1)[0]
for token in ("m_patientSensorAdmissionNs = monotonicNowNs();", "m_lastSensorData = sensor::SensorData();", "m_lastSensorArrivalNs = 0;", "m_lastManualCaptureArrivalNs = 0;", "m_hasPreviewTimestampOrigin = false;"):
    assert token in patient_switch, token
frame_handler = measurement_source.split("void MeasurementTab::onSensorDataReceived(", 1)[1].split("void MeasurementTab::enqueueMeasurementSample(", 1)[0]
assert frame_handler.index("arrivalNs < m_patientSensorAdmissionNs") < frame_handler.index("m_trainingMeasurementEngine->ingest(input)")
assert "arrivalNs <= m_lastSensorArrivalNs" in frame_handler
manual = measurement_source.split("void MeasurementTab::onReadSingleSample()", 1)[1].split("void MeasurementTab::onSelectionChanged()", 1)[0]
assert manual.index("m_lastSensorArrivalNs <= m_lastManualCaptureArrivalNs") < manual.index("readSingleSample(value,") < manual.index("m_lastManualCaptureArrivalNs = m_lastSensorArrivalNs;")

# Reserve two columns for each independent marker, including inactive rows.
menu_rows = tui[tui.index("const bool highlighted = i == selected;"):]
menu_rows = menu_rows[:menu_rows.index("drawModule(screens[active].id")]
assert 'const std::string selection = highlighted ? "> " : "  ";' in menu_rows
assert 'const std::string marker = i == active ? "* " : "  ";' in menu_rows
assert 'drawText(y, 3, selection + marker + screens[i].title, 18);' in menu_rows
