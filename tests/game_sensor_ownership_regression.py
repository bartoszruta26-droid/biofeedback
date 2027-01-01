#!/usr/bin/env python3
"""Ensure the application owns the only serial data stream and routes SI force."""
from pathlib import Path

games = sorted(Path("src/games").glob("*Game.cpp"))
if not games:
    raise SystemExit("Missing game sources")
for path in games:
    source = Path(path).read_text(encoding="utf-8")
    for forbidden in ("setDataCallback(", "setConnectionCallback(", "startAsyncReading("):
        if forbidden in source:
            raise SystemExit(f"{path}: game must not own serial callbacks ({forbidden})")

# BF-102/108: raw, unitless serial callbacks must not bypass the normalized mailbox.
for game in ("SinGame", "PongGame"):
    for path in (f"src/games/{game}.cpp", f"include/games/{game}.hpp"):
        if "onSensorDataReceived" in Path(path).read_text(encoding="utf-8"):
            raise SystemExit(f"{path}: legacy raw sensor slot must not be exposed")

main = Path("src/gui/MainWindow.cpp").read_text(encoding="utf-8")
training = Path("src/tab/TrainingTab.cpp").read_text(encoding="utf-8")
measurement = Path("src/tab/MeasurementTab.cpp").read_text(encoding="utf-8")
if "gameMeasurementEngine->subscribe" not in main or "enqueueGameSensorInput(std::abs(sample.value), sample.ingestMonotonicNs, valid)" not in main:
    raise SystemExit("MainWindow must subscribe to calibrated force and enqueue global game input")
if ("m_pendingGameSensorInput = value" not in main or
        "m_gameSensorInputAvailable = true" not in main or
        "forwardSensorToGame(latestValue, latestArrivalNs, latestValid)" not in main):
    raise SystemExit("MainWindow must coalesce game control to the newest valid sensor value")
# BF-082 part 2: preserve committed sample provenance through the standalone
# game mailbox. Invalid or expired input must stop the simulation, not silently
# retain the preceding force. A newly started game must not consume old input.
for required in (
    "enqueueGameSensorInput(std::abs(sample.value), sample.ingestMonotonicNs, valid)",
    "m_pendingGameSensorArrivalNs = arrivalNs",
    "m_pendingGameSensorValid = valid",
    "m_gameSignalWatchdog.begin(monotonicNowNs())",
    "m_gameSignalWatchdog.accept(arrivalNs, monotonicNowNs(), valid)",
    "m_gameSignalWatchdog.expired(monotonicNowNs())",
    "pauseGameForSignalLoss()",
    "m_gameSignalTimer.setSingleShot(true)",
    "m_gameSignalTimer.setTimerType(Qt::PreciseTimer)",
    "m_gameSignalWatchdog.clear()",
):
    if required not in main:
        raise SystemExit("BF-082: missing standalone game freshness guard: " + required)
header = Path("include/gui/MainWindow.hpp").read_text(encoding="utf-8")
if "void forwardSensorToGame(double value);" in header or "onSensorDataForGame(double value)" in main:
    raise SystemExit("BF-082: timestamp-free standalone game route remains")
if ("m_trainingMeasurementEngine->ingest(input)" not in measurement or
        "rawToNewtons(data.value, forceNewtons)" not in measurement or 'input.unit = "N"' not in measurement):
    raise SystemExit("MeasurementTab must publish locally calibrated force in SI newtons")
if "setMeasurementEngine" not in training or "m_measurementEngine->subscribe" not in training:
    raise SystemExit("TrainingTab must consume the shared MeasurementEngine stream")
if "addDataCallback(" in training or "onSensorDataReceived" in training:
    raise SystemExit("TrainingTab must not create a second serial sample path")
if "const double force = std::abs(sample.value)" not in training:
    raise SystemExit("TrainingTab must use calibrated tensile force in newtons")
if "!sample.isValid()" not in training or 'sample.unit != "N"' not in training:
    raise SystemExit("TrainingTab must reject invalid or non-mass canonical samples")
if "if (!m_serialPort || !m_serialPort->isConnected())" not in training:
    raise SystemExit("Training must refuse to start without a connected sensor")
if "games::forcePercent(value, m_gameReferenceN)" not in main or "games::forcePercent(force," not in training:
    raise SystemExit("All games must normalize calibrated force using the shared exercise reference")
if "handleTimedInput(percent, arrivalNs)" not in main or "handleTimedInput(gameInput, sample.ingestMonotonicNs)" not in training:
    raise SystemExit("Game gesture duration requires monotonic timestamps from both SI routes")
if "m_sensorThreshold(30.0)" not in Path("src/games/MarioGame.cpp").read_text(encoding="utf-8"):
    raise SystemExit("Mario input threshold must match 0-100 normalized game input")
game_engine = Path("src/games/GameEngine.cpp").read_text(encoding="utf-8")
training = Path("src/tab/TrainingTab.cpp").read_text(encoding="utf-8")
arkanoid = Path("src/games/ArkanoidGame.cpp").read_text(encoding="utf-8")
if "m_gameTimer->setInterval(4)" not in game_engine:
    raise SystemExit("Game loop must pump the 240 Hz fixed-step simulation at a stable cadence")
if "m_liveUiTimer->setInterval(8)" not in training:
    raise SystemExit("TrainingTab must refresh the latest game-control sample at 120 Hz")
if "std::exp(-dt/0.025)" not in arkanoid:
    raise SystemExit("Arkanoid paddle must interpolate between sensor samples")
if "setAttribute(Qt::WA_OpaquePaintEvent, true)" not in game_engine:
    raise SystemExit("Game widget must avoid redundant background painting")
engine_header = Path("include/games/GameEngine.hpp").read_text(encoding="utf-8")
if "kFixedSimulationStepSeconds = 1.0 / 240.0" not in engine_header:
    raise SystemExit("The timer must drive a shared 240 Hz simulation step")
print("Centralized game sensor ownership and smoothness regression passed")
