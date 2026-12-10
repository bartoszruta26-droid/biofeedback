#!/usr/bin/env python3
"""Guard against concurrent serial readers in the desktop measurement tab."""
from pathlib import Path

source = Path("src/tab/MeasurementTab.cpp").read_text(encoding="utf-8")
header = Path("include/tab/MeasurementTab.hpp").read_text(encoding="utf-8")
for forbidden in ("readData(", "tryReadData(", "m_timer", "onTimerTick"):
    if forbidden in source or forbidden in header:
        raise SystemExit(f"MeasurementTab must use the shared asynchronous stream ({forbidden})")

manual_start = source.index("void MeasurementTab::onReadSingleSample()")
manual_end = source.index("void MeasurementTab::onSelectionChanged()", manual_start)
manual = source[manual_start:manual_end]
if "m_lastSensorData" not in manual or "readSingleSample(value, m_lastSensorData.timestamp, m_lastSensorData.value, true," not in manual:
    raise SystemExit("Manual capture must reuse the latest asynchronous frame, timestamp and raw ADC value")
if "if (m_isMeasuring)" not in manual or "AKTYWNY POMIAR ZAPISUJE PRÓBKI AUTOMATYCZNIE" not in manual:
    raise SystemExit("Manual capture must not replay a sample while the asynchronous session is recording")

# BF-030 first boundary: preview and manual capture must not plot or
# archive a fabricated zero timestamp when a frame lacks device time.
manual_guard = "if (!m_lastSensorData.isValid || !m_lastSensorData.hasTimestamp)"
if manual_guard not in manual or manual.index(manual_guard) > manual.index("readSingleSample(value,"):
    raise SystemExit("BF-030: manual capture must require an explicit device timestamp")

preview_start = source.index("void MeasurementTab::onSensorDataReceived(")
preview_end = source.index("void MeasurementTab::enqueueMeasurementSample(", preview_start)
preview = source[preview_start:preview_end]
preview_guard = "if (!data.isValid || !data.hasTimestamp)"
if preview_guard not in preview or preview.index(preview_guard) > preview.index("m_forcePlot->addSample(previewValue"):
    raise SystemExit("BF-030: idle preview must require an explicit device timestamp")
if preview.index("m_lastSensorData = data;") > preview.index(preview_guard):
    raise SystemExit("Invalid or untimed frames must replace cached manual input")

# BF-030 part 2: queued raw frames retain their original host arrival time
# and cannot be consumed after replacing the serial binding.
binding_start = source.index("void MeasurementTab::setSerialConnection(")
binding_end = source.index("bool MeasurementTab::isArduinoConnected()", binding_start)
binding = source[binding_start:binding_end]
for required in (
    "++m_serialBindingGeneration",
    "const auto bindingGeneration = m_serialBindingGeneration",
    "const auto arrivalNs = monotonicNowNs()",
    "if (bindingGeneration != m_serialBindingGeneration) return;",
    "onSensorDataReceived(data, arrivalNs)",
    "m_lastSensorArrivalNs = 0",
    "m_hasPreviewTimestampOrigin = false",
):
    if required not in binding:
        raise SystemExit("BF-030: missing queued frame provenance guard: " + required)
if binding.index("const auto arrivalNs = monotonicNowNs()") > binding.index("QMetaObject::invokeMethod"):
    raise SystemExit("BF-030: capture arrival time before GUI dispatch")
if "m_lastSensorArrivalNs" not in header or "m_serialBindingGeneration" not in header:
    raise SystemExit("BF-030: cache provenance is not retained")
if "freshSerialFrame(m_lastSensorArrivalNs, monotonicNowNs())" not in manual:
    raise SystemExit("BF-030: manual capture can reuse expired data")
if "const bool fresh = freshSerialFrame(arrivalNs, monotonicNowNs())" not in preview or \
        "data.isValid && fresh && rawToNewtons" not in preview:
    raise SystemExit("BF-030: delayed frames can become newly valid calibrated input")
if "m_lastSensorArrivalNs = arrivalNs;" not in preview or "if (!fresh)" not in preview:
    raise SystemExit("BF-030: delayed preview or manual cache is not invalidated")

# The desktop adapter always commits unmodified ADC counts. The durable journal
# stores those counts independently of the currently selected presentation unit.
if '"desktop-hx711", "count"' not in source:
    raise SystemExit("Desktop acquisition must always use raw count units")
if 'record["unit"] = "count"' not in source or 'record["rawValue"] = sample.rawValue' not in source:
    raise SystemExit("Every acquired sample must be durably archived as RAW with its ADC value")
handler_start = source.index("void MeasurementTab::onMeasurementSample")
handler_end = source.index("// MeasurementTab - Konwersja jednostek", handler_start)
handler = source[handler_start:handler_end]
if "sample.isValid()" not in handler or 'sample.unit != "count"' not in handler:
    raise SystemExit("RAW display must consume valid canonical count samples")
if "rawToNewtons(raw, forceNewtons)" not in handler:
    raise SystemExit("Calibrated display must convert raw counts in the desktop GUI")
if "CalibrationMath::convertRaw" not in source or "CalibrationProfileStore::load" not in source:
    raise SystemExit("Desktop calibration must be loaded from the validated configuration profile")
if "m_measurementEngine->subscribe" not in source:
    raise SystemExit("MeasurementTab must subscribe to the shared measurement engine")
if "m_showRawValues(true)" not in source or "m_currentUnit(ForceUnit::Raw)" not in source:
    raise SystemExit("RAW values must be the default desktop presentation")
if 'm_unitSelector->addItem(tr("RAW (ADC)")' not in source or "m_btnToggleRaw" in source:
    raise SystemExit("RAW diagnostic mode must be available in the single unit selector")
unit_policy = source[source.index("bool MeasurementTab::canChangeUnit()"):source.index("void MeasurementTab::updateUnitDisplay()")]
for token in ("!m_isMeasuring", "m_recordedSamples.isEmpty()", "m_rawForceBuffer.isEmpty()", "!hasRepetitions", "m_sampleJournalPath.isEmpty()"):
    assert token in unit_policy, token
assert "m_unitSelector->setEnabled(available);" in unit_policy
assert unit_policy.index("if (!canChangeUnit())") < unit_policy.index("if (!loadCalibrationProfile(&error))")
assert "recorded.value =" not in unit_policy and "recorded.unit =" not in unit_policy
assert "if (m_recordedSamples.size() == 1) updateUnitSelection();" in source
assert 'QGroupBox(tr("Ustawienia karty")' in source
if "if (!m_serialPort || !m_serialPort->isConnected())" not in source:
    raise SystemExit("Measurement must refuse to start without a connected sensor")
# MENU-019: calibration details show only the last validation snapshot.
# No operator presentation action reloads the file or mutates acquisition.
assert 'measurementCalibrationStatus' in source and 'measurementCalibrationDetails' in source
assert 'm_calibrationStatusLabel->setTextFormat(Qt::PlainText);' in source
assert '&MeasurementTab::showCalibrationDetails' in source
details = source[source.index("void MeasurementTab::showCalibrationDetails()"):source.index("bool MeasurementTab::loadCalibrationProfile(")]
assert 'dialog.setTextFormat(Qt::PlainText);' in details
assert 'dialog.setDetailedText(' in details
assert 'm_calibrationProfilePath' in details and 'm_calibrationLoadError' in details
for forbidden in ("loadCalibrationProfile(", "readCalibrationProfile(", "clearHistory(", "setCurrentUnit(", "resetSession(", "QFile"):
    assert forbidden not in details, forbidden
wrapper = source[source.index("bool MeasurementTab::loadCalibrationProfile("):source.index("bool MeasurementTab::readCalibrationProfile(")]
assert wrapper.index("readCalibrationProfile(&loadError)") < wrapper.index("m_calibrationLoadError = loadError;") < wrapper.index("updateCalibrationStatus();")
assert 'm_calibrationProfilePath = profilePath;' in source
print("Single-reader measurement regression passed")
