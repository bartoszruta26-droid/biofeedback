#!/usr/bin/env python3
"""Static guards for desktop layout, tensile sensor polarity and game windows."""
from pathlib import Path
import re
ROOT = Path(__file__).resolve().parents[1]

def read(path):
    return (ROOT / path).read_text(encoding="utf-8")

main = read("src/gui/MainWindow.cpp")

# Keep the Polish menu headings reachable through distinct mnemonics.
# This is a source check, not a claim that a given window manager forwards Alt.
menu_bar_setup = main.split("void MainWindow::setupMenuBar()", 1)[1].split(
    "void MainWindow::setupStatusBar()", 1
)[0]
menu_bar_headings = [
    line.split('bar->addMenu(tr("', 1)[1].split('"));', 1)[0]
    for line in menu_bar_setup.splitlines()
    if 'bar->addMenu(tr("' in line
]
assert menu_bar_headings == ["&Aplikacja", "&Widok", "&Narzędzia", "&Pomoc"], menu_bar_headings

application = read("src/core/Application.cpp")
measurement = read("src/tab/MeasurementTab.cpp")
# Selecting a displayed result series must expose the control's purpose.
assert 'm_biomechSeriesSelector->setAccessibleName(tr("Wyniki serii"));' in measurement, (
    "Results-series selector has no explicit accessible name"
)
assert 'seriesLabel->setBuddy(m_biomechSeriesSelector);' in measurement
training = read("src/tab/TrainingTab.cpp")
# Give the configuration popup its own accessible name, not the window's name.
plan_popup = training.split("auto* planMenu = new QMenu(planFiles);", 1)[1].split("planFiles->setMenu(planMenu);", 1)[0]
assert 'planMenu->setAccessibleName(tr("Pliki planu treningowego"));' in plan_popup
assert plan_popup.count("planMenu->addAction(") == 2
for callback in ("onLoadPlan", "onExportPlan"):
    assert plan_popup.count(f"&TrainingTab::{callback}") == 1
patient = read("src/tab/PatientTab.cpp")
assert 'Ocena funkcjonalna ICF' in patient
assert 'openIcfAssessmentDialog()' in patient
assert 'icf-functional-screening-v1' in patient
assert '"b280"' in patient and '"b710"' in patient and '"b730"' in patient
assert '"d410"' in patient and '"d450"' in patient and '"d850"' in patient
assert '"e310"' in patient and '"e580"' in patient
assert '"s730"' in patient and '"s750"' in patient and '"s760"' in patient and '"s770"' in patient
assert '"Nie oceniono"' in patient
assert '"-8 — bariera, stopień nieokreślony"' in patient
assert '"+8 — ułatwiacz, stopień nieokreślony"' in patient
assert 'const QList<int> values = {-99, 0, -1, -2, -3, -4, 1, 2, 3, 4, -8, 8, 9}' in patient

# Stable action names let GUI checks find commands without relying on translations.
menu_action_ids = main.split("void MainWindow::setupMenuBar()", 1)[1].split(
    "void MainWindow::setupStatusBar()", 1
)[0]
for action, name in (
    ("m_actionConfig", "applicationPreferences"),
    ("m_actionExit", "applicationQuit"),
    ("m_actionFullscreen", "applicationFullscreen"),
    ("m_actionAbout", "applicationAbout"),
):
    assert f'{action}->setObjectName(QStringLiteral("{name}"));' in menu_action_ids, (
        f"{action} must retain its stable test identifier"
    )




# Keep the separate views and destructive exit visible in their intended menus.
assert (
    0 <= menu_action_ids.find("m_actionConfig = appMenu->addAction(")
    < menu_action_ids.find("appMenu->addSeparator();")
    < menu_action_ids.find("m_actionExit = appMenu->addAction(")
), "the exit action must stay separated from preferences in the Application menu"
assert "m_actionFullscreen = viewMenu->addAction(" in menu_action_ids, "fullscreen belongs in View"
assert "m_actionAbout = helpMenu->addAction(" in menu_action_ids, "About belongs in Help"

assert 'currentData().toInt()' in patient
assert 'patientIcfAssessmentChanged' in patient
assert 'patientIcfAssessmentChanged' in application
assert 'icf_assessment' in application
assert 'icf_assessment_history' in application
assert 'assessmentHistory.size() > 100' in application
assert 'previousAlreadyArchived' in application
assert 'assessmentHistory.append(previousAssessment)' in application
# A file-menu click opens the format picker, never a default import or export.
for control, popup in (("m_btnFileLoad", "loadMenu"), ("m_btnFileSave", "saveMenu")):
    body = measurement.split(f"{control} = new QToolButton", 1)[1]
    menu_source, _ = body.split(f"{control}->setMenu({popup});", 1)
    assert f"{control}->setPopupMode(QToolButton::InstantPopup);" in menu_source, (
        f"{control} must open the format menu directly"
    )
    assert f"{control}->setDefaultAction(" not in measurement
    assert menu_source.count(f"{popup}->addAction(") == 2, (
        f"{popup} should keep the distinct CSV and JSON choices"
    )


assert 'icf_assessment_history' in application

assert 'setPatientIcfAssessment(' in application
# Recheck training-plan export scope after the save dialog returns.
training_plan_export_scope = training.split("void TrainingTab::onExportPlan()", 1)[1]
training_plan_export_scope = " ".join(
    training_plan_export_scope.split("void TrainingTab::onStartStopClicked()", 1)[0].split()
)
plan_context_guard = "if (m_stateMachine.running() || patient != m_currentPatientPesel) return;"
assert plan_context_guard in training_plan_export_scope, "export plan guard after the dialog is missing"
assert (
    training_plan_export_scope.index("const QString patient = m_currentPatientPesel;")
    < training_plan_export_scope.index("QFileDialog::getSaveFileName")
    < training_plan_export_scope.index(plan_context_guard)
    < training_plan_export_scope.index("if (!filename.isEmpty())")
    < training_plan_export_scope.index("exportTrainingPlan(filename)")
)
assert training_plan_export_scope.count("exportTrainingPlan(filename)") == 1

assert 'Historia ICF' in patient
assert 'openIcfAssessmentHistoryDialog()' in patient
assert 'm_icfAssessmentHistories' in patient
assert 'icf_assessment_history' in application
assert 'patient.value(QStringLiteral("icf_assessment_history")).toArray()' in application
assert 'm_patientTab->setPatientIcfAssessment(pesel, assessment, assessmentHistory)' in application
assert 'capacity != -99' in patient
assert 'structureExtent' in patient and 'structureNature' in patient and 'structureLocation' in patient
assert 'QStringLiteral("extent")' in patient and 'QStringLiteral("nature")' in patient and 'QStringLiteral("location")' in patient
assert 'extent != -99' in patient



outline = read("src/tab/OutlineTab.cpp")
# Manual Y bounds describe view-only changes, not clinical thresholds.
for spin, hint, boundary in (("yMinSpin", "yMinHint", "Dolna"), ("yMaxSpin", "yMaxHint", "Górna")):
    assert f'const auto {hint} = tr("{boundary} granica widoku wykresu w niutonach. Nie zmienia próbek ani progów pomiaru.");' in outline
    assert f"{spin}->setToolTip({hint});" in outline
    assert f"{spin}->setAccessibleDescription({hint});" in outline
assert 'm_outlineCombo->setAccessibleName(tr("Konspekt"));' in outline, (
    "missing accessible name for the outline selector"
)
assert "m_outlineLabel->setBuddy(m_outlineCombo);" in outline
debug = read("src/tab/DebugTab.cpp")
graph = read("src/gui/GraphWidget.cpp")
games = [read(path) for path in (
    "src/games/PongGame.cpp",
    "src/games/FlappyBirdGame.cpp",
    "src/games/SinGame.cpp",
    "src/games/MarioGame.cpp",
    "src/games/GameEngine.cpp",
)]
measurement_header = read("include/tab/MeasurementTab.hpp")

assert 'const bool valid = sample.isValid() && sample.unit == "N" &&' in main
assert "std::isfinite(sample.value)" in main
assert "enqueueGameSensorInput(std::abs(sample.value), sample.ingestMonotonicNs, valid)" in main
assert "if (hasInvalid) forwardSensorToGame(0.0, invalidArrivalNs, false)" in main
assert "std::abs(sample.value)" in main
assert "m_gameWindow->showFullScreen();" in main
assert "QShortcut(QKeySequence(Qt::Key_Escape), m_gameWindow)" in main
# Preserve the platform's native shortcuts for global menu actions.
for action, standard_key in (
    ("m_actionConfig", "Preferences"),
    ("m_actionExit", "Quit"),
    ("m_actionAbout", "HelpContents"),
):
    assert f"{action}->setShortcut(QKeySequence::{standard_key});" in main, f"{action} must use {standard_key}"
assert "gameMeasurementEngine->subscribe" in main
assert "m_measurementTab->hasCalibrationProfile()" in main

# The card's “profile details” command reads the last known state; opening
# it must not reload the profile or change the current measurement mode.
calibration_preview = measurement.split("void MeasurementTab::showCalibrationDetails()", 1)[1]
calibration_preview = calibration_preview.split("\n}\n", 1)[0]
assert "&MeasurementTab::showCalibrationDetails" in measurement
assert "QMessageBox::Information" in calibration_preview and "Qt::PlainText" in calibration_preview
for side_effect in ("loadCalibrationProfile(", "readCalibrationProfile(", "QFile", "resetSession(", "setCurrentIndex("):
    assert side_effect not in calibration_preview, f"calibration details must not execute {side_effect}"

assert "m_measurementTab->trainingMeasurementEngine()" in main
assert "m_gameWindow->showFullScreen();" in training
assert "QDialog(this, Qt::Window)" in training

# The results command is separate from the plan-file menu and never acts
# after a cancelled dialog or a context change while choosing a path.
assert 'm_btnSave->setObjectName(QStringLiteral("trainingExportResults"));' in training
assert "connect(m_btnSave, &QPushButton::clicked, this, &TrainingTab::onSaveResults);" in training
training_results = training.split("void TrainingTab::onSaveResults()", 1)[1]
training_results = training_results.split("\n}\n", 1)[0]
assert "exportResultsToCSV(filename)" in training_results, "results command must export results, not the plan"
assert "exportTrainingPlan(" not in training_results
assert training_results.index("QFileDialog::getSaveFileName") < training_results.index(
    "if (m_stateMachine.running() || patient != m_currentPatientPesel) return;"
) < training_results.index("if (!filename.isEmpty())") < training_results.index("exportResultsToCSV(filename)")

assert "m_btnOpenGame" in training
assert "showGameWindow();" in training
assert 'input.unit = "N";' in measurement
assert "rawToNewtons(data.value, forceNewtons)" in measurement
assert "trainingMeasurementEngine()" in measurement_header
assert 'sample.unit != "N"' in training
assert "const double force = std::abs(sample.value);" in training
assert "m_currentGame->handleTimedInput(gameInput, sample.ingestMonotonicNs);" in training
assert "m_trainingMeasurementEngine->ingest(input);" in measurement
assert "m_trainingTab->setMeasurementEngine(m_measurementTab->trainingMeasurementEngine());" in main
assert "selectedGame->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);" in main
# The Training Plan toolbutton chooses an operation; it has no default I/O action.
plan_controls = training[training.index("auto* planFiles = new QToolButton("):
                         training.index("configLayout->addWidget(planFiles);")]
assert "planFiles->setPopupMode(QToolButton::InstantPopup);" in plan_controls
assert "planFiles->setMenu(planMenu);" in plan_controls
assert "planFiles->setDefaultAction(" not in plan_controls
assert plan_controls.count("planMenu->addAction(") == 2
assert "connect(importPlan, &QAction::triggered, this, &TrainingTab::onLoadPlan);" in plan_controls
assert "connect(exportPlan, &QAction::triggered, this, &TrainingTab::onExportPlan);" in plan_controls
assert "connect(planFiles, &QToolButton::clicked" not in plan_controls

# Measurement and training use an 89:11 horizontal workspace: visual content
# Cancelling the outline chooser must not call the JSON importer.
outline_chooser_start = outline.index("connect(m_loadOutlineButton, &QPushButton::clicked")
outline_chooser = " ".join(outline[outline_chooser_start:
    outline.index("connect(m_startButton", outline_chooser_start)].split())
assert "QFileDialog::getOpenFileName(" in outline_chooser
assert 'tr("Pliki JSON (*.json)")' in outline_chooser
assert outline_chooser.count("loadOutlineFromFile(") == 1
assert "if (!filename.isEmpty()) { loadOutlineFromFile(filename); }" in outline_chooser, (
    "closing the outline chooser without a file must leave the current selection unchanged"
)

# remains on the left while configuration is isolated in a compact sidebar.
for source in (measurement, training):
    assert "QSplitter(Qt::Horizontal" in source
    assert "class ProportionalWorkspaceSplitter final : public QSplitter" in source
    assert "void resizeEvent(QResizeEvent* event) override" in source
    assert "const int visualWidth = availableWidth * 89 / 100;" in source
    assert "setSizes({visualWidth, availableWidth - visualWidth});" in source
    assert "auto* visualScroll = new QScrollArea(workspaceSplitter);" in source
    assert "auto* optionsScroll = new QScrollArea(workspaceSplitter);" in source
    assert "QSplitter::splitterMoved" in source
    assert "const int availableWidth = workspaceSplitter->width() - workspaceSplitter->handleWidth();" in source
    assert "const int maxVisualWidth = availableWidth * 89 / 100;" in source
    assert "if (position < maxVisualWidth)" in source
    assert "workspaceSplitter->setSizes({maxVisualWidth, availableWidth - maxVisualWidth});" in source

# Exercise the sidebar-width constraint at common desktop resolutions. The
# drag handle may reduce the sidebar freely, but may never exceed 11%.
for viewport_width in (1024, 1280, 1366, 1600, 1920, 2560):
    available = viewport_width - 5
    max_visual = available * 89 // 100
    max_options = available - max_visual
    assert max_options <= available * 0.11 + 1
    for dragged_position in (0, available // 2, max_visual, available):
        visual = max(dragged_position, max_visual)
        options = available - visual
        assert options <= available * 0.11 + 1

assert "optionsLayout->addLayout(m_controlLayout);" in measurement
assert "QApplication::setFont(QFont(\"Arial\", 8));" in main
assert "m_scanPortsButton->setAccessibleDescription(m_scanPortsButton->toolTip());" in main
assert 'm_scanPortsButton->setToolTip(tr("Sprawdź listę portów bez nawiązywania połączenia"));' in main
navigation_style = read("include/gui/NavigationStyle.hpp")
assert "QWidget{font-size:8pt;}" in navigation_style
assert "m_exerciseSelector->setMinimumWidth(0);" in training
# No secondary tab or custom graph may reintroduce oversized explicit fonts.
for source in (patient, outline, debug, graph):
    assert 'QFont("Arial", 10' not in source
    assert 'QFont("Arial", 11' not in source
    assert 'QFont("Arial", 12' not in source
    assert 'QFont("Arial", 14' not in source
assert 'QFont("Sans Serif", 12' not in outline
assert 'QFont("Sans Serif", 14' not in outline
assert 'QFont("Courier New", 9' not in debug
assert "titleFont.setPointSize(12);" not in graph
# Keep Diagnostic view preferences separate from the log commands.
assert "m_filterBox->setLayout(m_filterLayout);" in debug
for control in ("m_filterCombo", "textFilter", "m_chkAutoScroll"):
    assert f"m_filterLayout->addWidget({control}" in debug, f"{control} belongs in Diagnostic view settings"
    assert f"m_controlLayout->addWidget({control}" not in debug, f"{control} is not a log command"
for action in ("m_btnClear", "m_btnExport"):
    assert f"m_controlLayout->addWidget({action});" in debug, f"{action} belongs in the Diagnostic toolbar"
    assert f"m_filterLayout->addWidget({action}" not in debug, f"{action} is not a view preference"


# Full-screen game HUD typography is compacted as well; only the title/score
# hierarchy remains moderately larger than ordinary controls.
for source in games:
    assert 'QFont("Arial", 36' not in source
    assert 'QFont("Arial", 24' not in source
    assert 'QFont("Arial", 16' not in source

assert "m_visualLayout->addWidget(m_liveBox, 3);" in measurement
assert "m_visualLayout->addWidget(m_statsBox);" in measurement
assert "m_visualLayout->addWidget(m_biomechBox);" in measurement
assert "m_visualLayout->addWidget(m_rawBox);" in measurement
assert "m_forcePlot->setMinimumHeight(360);" in measurement
assert "setMinimumHeight(280);" in training
assert "QSizePolicy::Expanding, QSizePolicy::Preferred" in training
assert "optionsLayout->addWidget(m_configBox);" in training
# Outline workspace: exercise media, game area, progress and live graph are left;
# outline selection, metadata and game/graph settings are right;
# primary session controls remain above the workspace.
assert "QSplitter(Qt::Horizontal, this)" in outline
assert "m_leftLayout = new QVBoxLayout(visualPanel);" in outline
assert "m_rightLayout = new QVBoxLayout(settingsPanel);" in outline
assert "m_rightLayout->addWidget(m_outlineGroup);" in outline
assert "m_rightLayout->addWidget(m_outlineInfoGroup);" in outline
assert "m_rightLayout->addWidget(m_gameSelectionGroup);" in outline
assert "m_gameLabel->setBuddy(m_gameCombo);" in outline, "the game picker lacks a label association"
assert 'm_gameCombo->setAccessibleName(tr("Gra ćwiczenia"));' in outline
assert "m_mainLayout->insertWidget(0, m_controlGroup);" in outline
assert 'settingsTabs->addTab(graphSettings, tr("Wykres"));' in outline
assert 'gridCheck->setToolTip(tr("Pokazuje linie pomocnicze wykresu. Program zapamiętuje wybór."));' in outline and 'gridCheck->setAccessibleDescription(gridCheck->toolTip());' in outline, "the grid setting must describe its presentation scope"
assert 'valuesCheck->setToolTip(tr("Pokazuje etykiety liczbowe na wykresie. Nie zmienia próbek; program zapamiętuje wybór."));' in outline and 'valuesCheck->setAccessibleDescription(valuesCheck->toolTip());' in outline, "the value-label setting must describe its presentation scope"
assert 'yMinSpin->setAccessibleName(tr("Minimum osi Y w niutonach"));' in outline, "the vertical-axis setting lacks its distinct accessible name"
assert 'yMaxSpin->setAccessibleName(tr("Maksimum osi Y w niutonach"));' in outline, "the vertical-axis setting lacks its distinct accessible name"
assert 'QPair<QWidget*, QString>(m_controlGroup' not in outline
assert 'QMessageBox::Yes | QMessageBox::No, QMessageBox::No' in outline
assert "m_leftLayout->addWidget(m_exerciseGroup);" in outline
assert "m_leftLayout->addWidget(m_gameAreaGroup, 1);" in outline
assert "new gui::GraphWidget(graphGroup)" in outline
assert "m_forceGraph->addDataPoint(sample.value, sample.timestamp)" in outline
assert "m_measurementEngine->subscribe" in outline
assert "sample.unit != \"N\"" in outline
assert "m_outlineTab->setMeasurementEngine(m_measurementTab->trainingMeasurementEngine());" in main
# User-facing desktop tab names: rehabilitation outlines and games.
assert 'm_tabWidget->addTab(m_outlineTab, navigation::icon' in main and 'tr("Konspekty")' in main
assert 'm_tabWidget->addTab(m_trainingTab, navigation::icon' in main and 'tr("Gry")' in main
# The persistent tab bar is the only module navigation on the desktop.
for duplicate in ('patientsButton', 'measurementsButton', 'trainingButton', 'openAvailableTab'):
    assert duplicate not in main, f"Redundant dashboard navigation: {duplicate}"
assert 'Wybierz kartę na górnym pasku' in main
# Session navigation has one availability policy in the tab bar.
session_navigation = main[main.index("const auto refreshSessionNavigation"):
                          main.index("m_tabWidget->setCurrentWidget(dashboard);")]
assert "m_trainingTab->isTrainingActive() || m_trainingTab->isTrainingPaused()" in session_navigation
assert "m_tabWidget->setTabEnabled(m_tabWidget->indexOf(page), available);" in session_navigation
assert "setAvailable(m_patientTab, !measuring && !training);" in session_navigation
assert "setAvailable(m_measurementTab, !training);" in session_navigation
assert "setAvailable(m_trainingTab, !measuring);" in session_navigation
for signal in ("trainingStarted", "trainingStopped", "measurementStarted", "measurementStopped"):
    assert f"::{signal}, this, refreshSessionNavigation);" in session_navigation
assert "button->setEnabled(available);" not in session_navigation
assert "refreshSessionNavigation();" in session_navigation
assert 'tr("🎮 Trening (Gry)")' not in main
assert 'tr("🎮 Trening (Outline)")' not in main
# The two Patient tab menu buttons open a choice rather than a default action.
import re as menu_re
for control, popup, actions in (
    ("m_icfMenuButton", "icfMenu", ("openIcfAssessmentDialog", "openIcfAssessmentHistoryDialog")),
    ("m_fileMenuButton", "files", ("importPatients", "exportPatients")),
):
    menu_setup = patient.split(f"{control} = new QToolButton", 1)[1]
    menu_binding = f"{control}->setMenu({popup});"
    assert menu_binding in menu_setup, control
    menu_setup = menu_setup.split(menu_binding, 1)[0]
    assert f"{control}->setPopupMode(QToolButton::InstantPopup);" in menu_setup, control
    assert f"{control}->setDefaultAction(" not in patient, control
    assert not menu_re.search(rf"connect\(\s*{control}\s*,\s*&Q(?:ToolButton|AbstractButton)::clicked", patient), control
    assert menu_setup.count(f"{popup}->addAction(") == 2, control
    for target in actions:
        assert menu_re.search(rf"&QAction::triggered,\s*this,\s*&PatientTab::{target}\b", menu_setup), target

# The rehabilitation workspace receives the repository UUID, not the PESEL
# or the legacy per-patient filesystem path.
assert "setCurrentPatientContext(const QString& patientUuid" in read("include/tab/OutlineTab.hpp")
patient_context = outline[outline.index("void OutlineTab::setCurrentPatientContext("):
                          outline.index("void OutlineTab::setResourceRepository(")]
assert "const QString nextPatient = patientUuid.trimmed();" in patient_context
assert "m_currentPatientUuid.compare(nextPatient, Qt::CaseInsensitive) != 0" in patient_context
assert patient_context.index("if (m_isSessionActive) endSession();") < patient_context.index("retirePendingForceSamples();") < patient_context.index("m_currentPatientUuid = nextPatient;") < patient_context.index("emit forceSeriesContextChanged();")
outline_samples = outline[outline.index("void OutlineTab::setMeasurementEngine("):
                          outline.index("bool OutlineTab::isSerialConnected()")]
assert "enqueueForceSample({std::abs(sample.value), timestamp, sample.ingestMonotonicNs});" in outline_samples
assert outline_samples.index("if (sample.ingress < m_forceSeriesAdmissionNs) continue;") < outline_samples.index("m_forceGraph->addDataPoint(sample.value, sample.timestamp)")
assert "if (!m_forceDrainScheduled)" in outline_samples
retire_samples = outline[outline.index("void OutlineTab::retirePendingForceSamples()"):
                         outline.index("void OutlineTab::enqueueForceSample(")]
assert "std::lock_guard<std::mutex> lock(m_forceQueueMutex);" in retire_samples
assert "m_forceQueue.erase(std::remove_if(" in retire_samples
assert retire_samples.index("m_forceSeriesAdmissionNs =") < retire_samples.index("m_forceQueue.erase(")
clear_graph = outline[outline.index("connect(clearGraphButton,"):outline.index("connect(exportGraphButton,")]
assert clear_graph.index("if (m_isSessionActive || patient != m_currentPatientUuid) return;") < clear_graph.index("retirePendingForceSamples();") < clear_graph.index("m_forceGraph->clear();")
assert outline_samples.index("if (sample.ingress < m_forceSeriesAdmissionNs) return;") < outline_samples.index("m_forceQueue.push_back(std::move(sample));")
assert "batch.size() < MaximumBatch" in outline_samples
assert "m_forceDrainScheduled = false;" in outline_samples
assert "patient.value(QStringLiteral(\"id\")).toString()" in application
assert "m_outlineTab->setCurrentPatientContext(" in application
assert "rehabilitationPatientContext" in outline
assert "setResourceRepository(m_sharedResources)" in read("src/core/Application.cpp")
assert "createRehabilitationEpisode()" in read("include/tab/OutlineTab.hpp")
assert "rehabilitation-episodes" in outline
assert "m_resourceRepository->create(QStringLiteral(\"rehabilitation-episodes\")" in outline
assert "{QStringLiteral(\"patient_id\"), m_currentPatientUuid}" in outline
assert "m_currentEpisodeUuid = m_episodeSelector->currentData().toString();" in outline
assert "rehabilitation-assessments" in outline
assert "baselineAssessment" in outline and "latestAssessment" in outline
assert "Porównanie: ocena początkowa → najnowsza" in outline
assert "Zmiany liczbowe wymagają interpretacji klinicznej" in outline

assert "createRehabilitationAssessment()" in read("include/tab/OutlineTab.hpp")
assert 'QStringLiteral("pain_nrs")' in outline
assert 'QStringLiteral("icf_assessment_ref")' in outline
assert 'QStringLiteral("id"), QUuid::createUuid().toString(QUuid::WithoutBraces)' in patient
assert 'currentIcf.value(QStringLiteral("id"))' in outline
assert 'icfAssessmentReference = currentIcf.value(QStringLiteral("assessed_at"))' in outline
assert 'legacy assessments without UUID retain timestamp compatibility' in outline

assert 'currentIcf.value(QStringLiteral("id"))' in outline
assert 'currentIcf.value(QStringLiteral("assessed_at")).toString() == reference' in outline
assert 'historicalId == icfReference' in read("src/data/JsonResourceRepository.cpp")
assert 'QUuid::createUuid().toString(QUuid::WithoutBraces)' in patient
assert 'icfAssessmentReference = currentIcf.value(QStringLiteral("id"))' in outline
assert 'icfTimestamp' not in outline
assert 'UUID' in read("docs/rehabilitation/OUTLINE_PATIENT_WORKFLOW.md")
assert 'Nie oceniono' in patient
assert 'refreshRehabilitationAssessments();' in outline[outline.index('if (!canUseRepository)'):outline.index('const QJsonArray episodes')]
assert 'refreshRehabilitationGoals();' in outline[outline.index('if (!canUseRepository)'):outline.index('const QJsonArray episodes')]
assert 'arg(assessmentCount)' in outline
assert 'Operacje sesji zostały zablokowane' in outline
session_refresh = outline[outline.index('void OutlineTab::refreshRehabilitationSession()'):outline.index('void OutlineTab::startRehabilitationSession()')]
assert 'm_startRehabilitationSessionButton->setEnabled(false);' in session_refresh
assert 'm_finishRehabilitationSessionButton->setEnabled(false);' in session_refresh
assert 'Operacje sesji zostały zablokowane' in session_refresh

assert 'const bool hasClinicalValue' in outline
assert 'payload.contains(QStringLiteral("functional_test"))' in outline
assert 'Powiązano z konkretną wersją oceny ICF' in outline
assert 'exportRehabilitationReportPdf()' in read("include/tab/OutlineTab.hpp")
assert 'Eksportuj raport epizodu do PDF' in outline
assert 'QPdfWriter writer(&pdfFile)' in outline
assert 'rehabilitation-assessments' in outline[outline.index('void OutlineTab::exportRehabilitationReportPdf()'):]
assert 'rehabilitation-observations' in outline[outline.index('void OutlineTab::exportRehabilitationReportPdf()'):]
assert 'responses.constBegin()' in outline[outline.index('void OutlineTab::exportRehabilitationReportPdf()'):]
assert 'resolveIcfReference' in outline
assert 'icfHistory = patient.value(QStringLiteral("icf_assessment_history"))' in outline
assert 'Oceny ICF powiązane z ocenami klinicznymi epizodu' in outline
assert 'linkedIcfDate' in outline
assert 'Nie można odczytać obserwacji' in outline
assert 'QFileInfo(outputPath).size() <= 0' in outline
assert 'raw.toInt() == -99' in outline
assert 'return tr("Nie oceniono")' in outline


assert 'PDF' in read("docs/rehabilitation/OUTLINE_PATIENT_WORKFLOW.md")




assert 'rehabilitationAssessmentType' in outline
assert 'QStringLiteral("follow_up")' in outline and 'QStringLiteral("final")' in outline
assert 'INVALID_REHABILITATION_ASSESSMENT_TYPE' in read("src/data/JsonResourceRepository.cpp")
assert 'Link the rehabilitation assessment to the exact ICF assessment version.' in outline
assert 'REHABILITATION_ICF_ASSESSMENT_NOT_FOUND' in read("src/data/JsonResourceRepository.cpp")
assert 'icf_assessment_history' in read("src/data/JsonResourceRepository.cpp")
assert 'QStringLiteral("rom_degrees")' in outline
assert 'QStringLiteral("strength_mrc")' in outline
assert 'QStringLiteral("swelling_cm")' in outline
assert "Missing measurement is not zero" in outline
assert "rehabilitation-goals" in outline
assert "createRehabilitationGoal()" in read("include/tab/OutlineTab.hpp")
assert 'QStringLiteral("baseline_value")' in outline
assert 'QStringLiteral("target_value")' in outline
assert "refreshRehabilitationGoals()" in outline
assert "startRehabilitationSession()" in read("include/tab/OutlineTab.hpp")
assert "finishRehabilitationSession()" in outline
assert "recordRehabilitation24HourFollowUp()" in outline
assert 'QStringLiteral("pre_session_pain_nrs")' in outline
assert 'QStringLiteral("post_session_pain_nrs")' in outline
assert 'QStringLiteral("pain_at_24h_nrs")' in outline
assert 'QStringLiteral("awaiting_24h")' in outline
assert "createRehabilitationObservation()" in read("include/tab/OutlineTab.hpp")
assert 'QStringLiteral("rehabilitation-observations")' in outline
assert 'QStringLiteral("exercise_name")' in outline
assert 'QStringLiteral("completed_sets")' in outline
assert 'QStringLiteral("completed_repetitions")' in outline
assert 'QStringLiteral("pain_at_24h")' in outline
assert "refreshRehabilitationObservations()" in outline
assert "m_resourceRepository->create(QStringLiteral(\"rehabilitation-assessments\")" in outline
assert "if (!m_resourceRepository->get(QStringLiteral(\"patients\"), m_currentPatientUuid," in outline
assert "Ocena nie została zapisana" in outline

# Assistive technology needs different names when the two file menus are open.
file_menu_names = []
for menu_symbol, button in (("saveMenu", "m_btnFileSave"), ("loadMenu", "m_btnFileLoad")):
    menu_start = f"auto* {menu_symbol} = new QMenu({button});"
    menu_end = f"{button}->setMenu({menu_symbol});"
    named_menu_source = measurement.split(menu_start, 1)[1].split(menu_end, 1)[0]
    assert menu_end in measurement, button
    label_start = f'{menu_symbol}->setAccessibleName(tr("'
    assert label_start in named_menu_source, f"{menu_symbol} needs an accessible name"
    label = named_menu_source.split(label_start, 1)[1].split('"));', 1)[0].strip()
    assert label, f"{menu_symbol} must not use a blank accessible name"
    file_menu_names.append(label.casefold())
assert len(set(file_menu_names)) == 2, "save and load menus need different accessible names"

# Preserve the protocol through the transactional loader, including the final commit.
outline_parser = outline[outline.index("bool OutlineTab::parseOutlineFile("):outline.index("bool OutlineTab::loadOutlineFromFile(")]
assert 'parsedOutline.clinicalProtocolHtml = root.value(QStringLiteral("clinicalProtocolHtml")).toString();' in outline_parser
assert 'ExercisePrescription::fromJson(exerciseObj, exercise.prescription,' in outline_parser
assert 'outline = parsedOutline;' in outline_parser
assert outline_parser.index('ExercisePrescription::fromJson(') < outline_parser.index('outline = parsedOutline;')
assert 'outline.clinicalProtocolHtml =' not in outline_parser
# Unsupported games must not be silently treated as successfully assigned.
assert 'if (!gameValue.isUndefined() && !gameValue.isString())' in outline_parser
assert outline_parser.index('!gameValue.isString()') < outline_parser.index('exercise.gameId = gameValue.toString().trimmed();')
setup = outline[outline.index('bool OutlineTab::validateCurrentSetup()'):outline.index('void OutlineTab::finishCurrentExercise()')]
assert 'games::canonicalGameId(exercise.gameId).isEmpty()' in setup
assert setup.index('games::canonicalGameId(exercise.gameId).isEmpty()') < setup.index('QMessageBox::question(')
# Both clinical outlines must be valid, non-empty, executable JSON plans.
import json
for outline_path in (
    "data/outlines/rehabilitacja-lakotka-kolana.json",
    "data/outlines/rehabilitacja-zespol-bolesnego-barku.json",
):
    with (ROOT / outline_path).open(encoding="utf-8") as stream:
        protocol = json.load(stream)
    assert protocol["id"] and protocol["clinicalProtocolHtml"]
    assert len(protocol["exercises"]) >= 8
    assert all(item["id"] and item["name"] and item["description"] for item in protocol["exercises"])
assert "visualLayout->addWidget(m_progressBox, 2);" in training
assert "visualLayout->addWidget(m_gameBox, 0);" in training
assert "visualLayout->addWidget(m_statsBox, 3);" in training
assert "QVBoxLayout* configLayout = new QVBoxLayout(m_configBox);" in training

# Re-check the context after the native chooser returns and do not import on Cancel.
plan_import = training.split("void TrainingTab::onLoadPlan()", 1)[1].split(
    "void TrainingTab::onExportPlan()", 1
)[0]
assert "if (m_stateMachine.running() || patient != m_currentPatientPesel) return;" in plan_import, "plan import must re-check context"
assert "if (!filename.isEmpty())" in plan_import, "plan import must honor Cancel"
assert (plan_import.index("if (m_stateMachine.running())")
        < plan_import.index("const QString patient = m_currentPatientPesel;")
        < plan_import.index("QFileDialog::getOpenFileName")
        < plan_import.index("if (m_stateMachine.running() || patient != m_currentPatientPesel) return;")
        < plan_import.index("if (!filename.isEmpty())")
        < plan_import.index("if (importTrainingPlan(filename))")), (
    "plan import must keep context and honor Cancel"
)
assert plan_import.count("importTrainingPlan(") == 1

# Training parameter fields remain readable in the compact sidebar, support
# keyboard mnemonic navigation and expose their meaning to assistive tools.
assert 'auto addTrainingField = ' in training
assert training.index('configLayout->addWidget(practice);') < training.index('configLayout->addWidget(togglePlan);')
assert 'planEditor->hide();' in training and 'planEditor->setVisible(expanded);' in training
assert 'planLayout->addWidget(m_btnAddExercise);' in training
assert 'planLayout->addWidget(m_btnRemoveExercise);' in training
assert 'label->setWordWrap(true);' in training
assert 'label->setBuddy(field);' in training
assert 'field->setAccessibleName(name);' in training
assert 'field->setToolTip(description);' in training
assert 'addTrainingField(tr("Ćw&iczenie:"), m_exerciseSelector, tr("Ćwiczenie"),' in training
assert 'addTrainingField(tr("Siła &celu [N]:"), m_targetForceSpin, tr("Siła celu w niutonach"),' in training
assert 'addTrainingField(tr("&Serie:"), m_seriesSpin, tr("Liczba serii"),' in training
assert 'addTrainingField(tr("Pow&tórzenia:"), m_repsSpin, tr("Powtórzenia w serii"),' in training
assert 'addTrainingField(tr("&Odpoczynek [s]:"), m_restTimeSpin, tr("Odpoczynek w sekundach"),' in training
assert 'addTrainingField(tr("&Gra:"), m_gameTypeCombo, tr("Gra treningowa"),' in training
assert 'm_targetForceSpin->setRange(0, MaximumTargetForceN);' in training
assert 'm_seriesSpin->setRange(1, MaximumSeriesCount);' in training
assert 'm_repsSpin->setRange(1, MaximumRepetitionsPerSeries);' in training
assert 'm_restTimeSpin->setRange(0, MaximumRestSeconds);' in training

assert "if (!rawToNewtons(raw, forceNewtons))" in measurement
assert "rawToNewtons(raw, forceNewtons) || forceNewtons < 0.0" not in measurement
# Diagnostic port status must keep the same translatable wording across reconnects.
diagnostic_port_text = read("src/tab/DebugTab.cpp")
for field, missing, connected in (
    ("m_lblPortName", "Port: ---", "Port: %1"),
    ("m_lblBaudRate", "Szybkość portu: ---", "Szybkość portu: %1 baud"),
):
    assert f'{field} = new QLabel(tr("{missing}"), this);' in diagnostic_port_text, field
    assert f'{field}->setText(tr("{missing}"));' in diagnostic_port_text, field
    assert f'{field}->setText(tr("{connected}").arg(' in diagnostic_port_text, field

# BF-052/058: show model estimates and the actual averaging definitions,
# and preserve the same metadata in saved measurement records.
assert 'BiomechanicalParams::isElasticModelDerived(i)' in measurement
assert 'Oszacowano (model Hooke' in measurement
assert 'sztywność niezwalidowana' in measurement
assert 'Nie jest to bezpośredni pomiar ruchu kończyny' in measurement
assert 'BiomechanicalParams::parameterDefinition(i)' in measurement
assert 'root["biomechanicalModel"] = QStringLiteral("hooke_linear_elastic_estimate")' in measurement
assert 'root["elasticStiffnessProvenance"] = QStringLiteral("operator_supplied_unverified")' in measurement
for definition in (
    "time_weighted_observed_intervals_or_sample_mean_fallback",
    "arithmetic_mean_of_repetition_means",
    "repetition_count_weighted_set_means",
):
    assert definition in measurement
assert 'Wprowadź zmierzoną sztywność układu sprężystego' in measurement
# BF-062/063: force-only heuristic is not a validated injury probability,
# and unsupported postural stability must not be presented as a measurement.
assert 'root["injuryRiskIndicatorInterpretation"] = QStringLiteral("unvalidated_force_time_heuristic")' in measurement
assert 'root["posturalStabilityInterpretation"] = QStringLiteral("requires_additional_sensor")' in measurement
assert 'if (result && status == ParameterAvailability::Available)' in measurement
assert 'case ParameterAvailability::RequiresAdditionalSensor:' in measurement
# Outline game result delivery must be one-way. Stopping the old game first
# prevents automatic exercise advancement from immediately deleting the new game.
assert 'connect(m_outlineTab, &tab::OutlineTab::gameFinished' not in main
game_finished = main[main.index('void MainWindow::onGameFinished(int score)'):]
assert 'const bool fromOutline = m_currentGameFromOutline;' in game_finished
assert game_finished.index('stopGame();') < game_finished.index('m_outlineTab->onGameFinished(score);')
assert 'if (m_currentGame == selectedGame) onGameFinished(score);' in main
assert 'connect(m_outlineTab, &tab::OutlineTab::requestGameStop' in main
# Failed game creation and a cancelled window must not leave the outline
# session running or award exercise completion.
start_game = main[main.index('void MainWindow::startGame('):main.index('void MainWindow::stopGame()')]
failure = start_game[start_game.index('const auto failStart ='):start_game.index('if (gameId.trimmed().isEmpty()')]
assert failure.index('m_outlineTab->stopSession();') < failure.index('QMessageBox::warning(')
assert 'forOutline && m_outlineTab && m_outlineTab->isSessionActive()' in failure
preflight = start_game[start_game.index('if (gameId.trimmed().isEmpty()'):start_game.index('// Every game receives')]
assert preflight.count('failStart(') == 4 and preflight.count('return;') == 5
reference_cancel = preflight[preflight.index('if (!accepted)'):preflight.index('m_gameReferenceN = reference')]
assert reference_cancel.index('delete selectedGame;') < reference_cancel.index('m_outlineTab->stopSession();') < reference_cancel.index('return;')
assert 'QMessageBox::warning(' not in preflight
cancel = start_game[start_game.index('connect(m_gameWindow, &QDialog::rejected'):start_game.index('const QRect available')]
assert 'if (m_currentGame != selectedGame) return;' in cancel
assert cancel.index('const bool fromOutline = m_currentGameFromOutline;') < cancel.index('stopGame();') < cancel.index('m_outlineTab->stopSession();')
assert 'fromOutline && m_outlineTab && m_outlineTab->isSessionActive()' in cancel
assert 'onGameFinished' not in cancel
outline_finish = outline[outline.index('void OutlineTab::finishCurrentExercise()'):outline.index('void OutlineTab::moveToNextExercise()')]
assert 'm_exerciseCompletionRecorded[m_currentExerciseIndex]' in outline_finish
assert outline_finish.index('m_exerciseCompletionRecorded[m_currentExerciseIndex] = true;') < outline_finish.index('++m_completedExercises;')
assert 'm_exerciseCompletionRecorded.fill(false, m_currentOutline.exercises.size());' in outline
# Selecting a new outline clears transient session progress even when deselecting.
outline_selection = outline[outline.index('void OutlineTab::onOutlineSelected(int index)'):outline.index('void OutlineTab::setCurrentExerciseIndex(int index)')]
for reset in ('m_completedExercises = 0;', 'm_exerciseScores.clear();',
              'm_exerciseCompletionRecorded.clear();', 'm_sessionStartTime = 0;'):
    assert outline_selection.index('if (m_isSessionActive) return;') < outline_selection.index(reset) < outline_selection.index('if (index <= 0')
assert 'm_currentExerciseIndex = -1;' in outline_selection
assert 'updateExerciseDisplay();' in outline_selection
assert 'updateProgressIndicators();' in outline_selection
assert 'if (!m_isSessionActive || m_isPaused) return;' in outline

# Outline pause is delegated to the game owner; a signal-loss pause is
# latched until restart and a manual resume starts a fresh input epoch.
assert 'emit requestGamePause(m_isPaused);' in outline
# The former session timer had an empty callback; lifecycle remains event-driven.
assert 'onSessionTimerTick' not in outline
assert 'm_sessionTimer' not in outline
assert 'm_sessionTimer' not in read('include/tab/OutlineTab.hpp')
# A comparison uses one coherent snapshot rather than fetching the graph repeatedly.
comparison = outline[outline.index("connect(compareSeriesButton, &QPushButton::clicked"):
                     outline.index("analysisTabs->addTab(new QLabel")]
assert comparison.count("m_forceGraph->getData()") == 1
assert "extractForceRepetitions(currentSamples)" in comparison
assert "calculateForceMetrics(currentSamples)" in comparison
status_update = outline[outline.index("auto updateGraphStatus ="):
                        outline.index("auto* graphStatusTimer =")]
assert "!graphStatusLabel->isVisible()" in status_update
assert "graphStatusLabel->text() != status" in status_update
assert 'm_currentGame->resume()' not in outline
pause_owner = main[main.index('void MainWindow::setOutlineGamePaused(bool paused)'):main.index('void MainWindow::pauseGameForSignalLoss()')]
assert 'm_gameSignalLost || !m_serialPort' in pause_owner
assert pause_owner.index('m_gameSignalWatchdog.begin(monotonicNowNs());') < pause_owner.index('m_currentGame->resume();')
assert 'm_gameSensorInputAvailable = false;' in pause_owner
assert 'm_gameInvalidInputAvailable = false;' in pause_owner
loss_handler = main[main.index('void MainWindow::pauseGameForSignalLoss()'):main.index('void MainWindow::onGameFinished(int score)')]
assert 'm_gameSignalLost = true;' in loss_handler
assert 'm_outlineTab->pauseSession();' in loss_handler
assert 'for (const auto& game : games::gameCatalog())' in training
assert 'for (const auto& game : games::gameCatalog())' in outline
assert 'unavailableIndexes' not in outline
assert 'const QSignalBlocker blocker(m_gameCombo);' in outline
# Preview navigation must not complete exercises or start/stop games.
for name, following in (('onPreviousExerciseClicked', 'onNextExerciseClicked'),
                        ('onNextExerciseClicked', 'onGameSelectionChanged')):
    navigation = outline[outline.index('void OutlineTab::' + name + '()'):
                         outline.index('void OutlineTab::' + following + '(')]
    preview = navigation[navigation.index('if (!m_isSessionActive) {'):
                         navigation.index('emit requestGameStop();')]
    assert 'setCurrentExerciseIndex(' in preview
    assert 'return;' in preview
    assert 'finishCurrentExercise();' not in preview
    assert 'requestGameStart' not in preview
assert 'const bool canNavigate = !m_isSessionActive || !m_isPaused;' in outline
assert 'm_isSessionActive ? total : total - 1' in outline
assert 'exercise.gameId.isEmpty() ? 0' in outline
assert 'm_gameCombo->setCurrentIndex(gameIndex);' in outline
# GUI menu audit: application-level actions, actual session ownership, and
# format-specific card actions. These are source guards, not click tests.
menu = main[main.index("void MainWindow::setupMenuBar()"):main.index("void MainWindow::setupStatusBar()")]
assert 'm_actionConfig->setStatusTip(tr("Otwiera ustawienia programu. Zmiany zatwierdza przycisk Zastosuj."));' in menu, "program preferences should explain how changes are applied"
assert menu.count('addAction(tr("') == 4
for card, names in (
    (main, ["deviceScan"]),
    (patient, ["patientFileMenu", "patientIcfMenu", "patientDelete"]),
    (measurement, ["measurementLoadMenu", "measurementTrends", "measurementResetSession", "measurementCalibrationDetails"]),
    (outline, ["outlineGraphExport", "exportRehabilitationReportPdf", "outlineGraphClear", "outlineGraphResetView"]),
    (training, ["trainingGameHelp", "trainingGameOptions", "trainingPlanFiles", "trainingExportResults"]),
    (read("src/tab/DebugTab.cpp"), ["diagnosticClear", "diagnosticExport"]),
):
    for name in names:
        assert f'setObjectName(QStringLiteral("{name}"))' in card, name
        assert menu.count(f'QStringLiteral("{name}")') == 1, name
assert menu.count("moveToTools(") == 18
# Commands belong to the advertised group even when their shortcuts still work.
for action, owner in (
    ("m_actionConfig", "appMenu"),
    ("m_actionExit", "appMenu"),
    ("m_actionFullscreen", "viewMenu"),
    ("m_actionAbout", "helpMenu"),
):
    assert f"{action} = {owner}->addAction(" in menu, f"{action} is in the wrong menu"
assert "m_actionStart" not in main and "m_actionStop" not in main
assert "m_actionClear" not in main and "m_actionExport" not in main
assert 'bar->setAccessibleName(tr("Menu programu Biofeedback"));' in menu, "the native menu bar needs an accessible name distinct from the tab bar"
assert 'm_actionExit->setStatusTip(tr("Zamknij program. Jeśli trwa sesja, program poprosi o potwierdzenie."));' in menu, "Quit action should explain confirmation during an active session"
assert "QKeySequence::Delete" not in menu
assert 'm_actionAbout->setStatusTip(tr("Pokaż wersję i informacje o programie"));' in menu, "About action should describe the version dialog in the status bar"
# The top-level commands retain a single callback and the platform shortcut.
# Quit must pass through closeEvent instead of bypassing the active-session prompt.
connections = main[main.index("void MainWindow::createConnections()"):]
for action, shortcut, callback in (
    ("m_actionConfig", "Preferences", "showSettingsDialog"),
    ("m_actionExit", "Quit", "close"),
    ("m_actionAbout", "HelpContents", "showAbout"),
):
    assert f"{action}->setShortcut(QKeySequence::{shortcut});" in menu
    route = f"connect({action}, &QAction::triggered, this, &MainWindow::{callback});"
    assert connections.count(route) == 1
    assert connections.count(f"connect({action}, &QAction::triggered,") == 1

close_handler = main[main.index("void MainWindow::closeEvent("):main.index("void MainWindow::onSamplingRateChanged(")]
assert "m_trainingTab->isTrainingPaused()" in close_handler
assert "QMessageBox::Yes | QMessageBox::No, QMessageBox::No" in close_handler
cancel_path = close_handler[close_handler.index("if (reply != QMessageBox::Yes)"):]
assert cancel_path.index("event->ignore();") < cancel_path.index("return;") < cancel_path.index("saveSettings();")

assert "showFullScreen();" in menu and "showNormal();" in menu
# F11 uses the actual window state even if the menu was never opened.
window_change = main[main.index("void MainWindow::changeEvent("):main.index("void MainWindow::showSettingsDialog()")]
assert "QEvent::WindowStateChange" in window_change, "Fullscreen action does not observe external window-state changes"
assert "m_actionFullscreen->setChecked(isFullScreen());" in window_change
assert "QSignalBlocker blocker(m_actionFullscreen);" in window_change
# Sync from the window manager must not emit the toggle action a second time.
fullscreen_sync = window_change.split(
    "if (event->type() == QEvent::WindowStateChange && m_actionFullscreen) {", 1
)
assert len(fullscreen_sync) == 2, "sync only when the fullscreen action exists and window mode changed"
fullscreen_sync = fullscreen_sync[1].split("}", 1)[0]
assert 0 <= fullscreen_sync.find("QSignalBlocker blocker(m_actionFullscreen);") < fullscreen_sync.find(
    "m_actionFullscreen->setChecked(isFullScreen());"
), "block the fullscreen action before syncing its checked state"
assert 0 <= menu.find("m_actionFullscreen->setChecked(isFullScreen());") < menu.find(
    "connect(m_actionFullscreen, &QAction::toggled"
), "initialize the fullscreen action from the window before connecting its handler"
assert "m_actionFullscreen->setShortcut(QKeySequence(Qt::Key_F11));" in menu
assert 'm_actionFullscreen->setStatusTip(tr("Pełny ekran zmienia widok okna bez przełączania karty."));' in menu, "missing fullscreen scope hint"

port_refresh = main[main.index("void MainWindow::refreshSerialPorts()"):]
assert "m_devicePortCombo->setAccessibleDescription(m_devicePortCombo->toolTip());" in port_refresh, (
    "the refreshed port list needs an accessible availability hint"
)
assert 'settings.setValue("navigation/comfortable", comfortable);' in main
assert 'applyNavigationStyle(settings.value("navigation/comfortable", false).toBool());' in main
assert 'settings.setValue("sampling/rate"' not in main
assert 'settings.setValue("graph/duration"' not in main
assert 'settings.setValue("measurement/unit"' not in main
connection_ui = main[main.index('m_connectDeviceButton->setText(connected'):main.index('void MainWindow::refreshSerialPorts()')]
assert connection_ui.index("m_connectDeviceButton->setToolTip(") < connection_ui.find(
    "m_connectDeviceButton->setAccessibleDescription(m_connectDeviceButton->toolTip());"
), "connection button must refresh its accessible guidance with its visible tooltip"
# About belongs to the main window and must not navigate away from the current card.
about = main[main.index("void MainWindow::showAbout()"):main.index("void MainWindow::closeEvent(")]
assert 'QMessageBox::about(this, tr("O aplikacji")' in about, "About must have the main window as parent"
assert "BIOFEEDBACK_BUILD_VERSION" in about, "the information command must show the built version"
assert "setCurrentIndex(" not in about and "setCurrentWidget(" not in about

assert 'm_measurementTab->onSaveData();' in main
assert 'm_measurementTab->requestResetSession();' in main
assert 'm_debugTab->clearTerminal();' in main
assert 'm_mainWindow->startDataCollection();' not in application
assert 'm_mainWindow->stopDataCollection();' not in application
assert 'MainWindow::dataCollectionStarted,' not in application
assert 'MainWindow::dataCollectionStopped,' not in application
assert 'emit dataCollectionStarted();' in main and 'emit dataCollectionStopped();' in main
# The global Quit command must leave an active or paused session open unless confirmed.
close_window = main[main.index("void MainWindow::closeEvent("):
                    main.index("void MainWindow::onSamplingRateChanged(")]
for state in ("isMeasurementActive()", "isTrainingActive()", "isTrainingPaused()", "isSessionActive()"):
    assert state in close_window.split("QMessageBox::question(", 1)[0], f"Quit must ask before closing: {state}"
assert "QMessageBox::Yes | QMessageBox::No, QMessageBox::No" in close_window, "Quit must default to No"
decline = "if (reply != QMessageBox::Yes) { event->ignore(); return; }"
close_normalized = " ".join(close_window.split())
assert decline in close_normalized, "Unconfirmed Quit must keep the window open"
assert close_normalized.index(decline) < close_normalized.index("saveSettings();") < close_normalized.index(
    "event->accept();"
), "An unconfirmed Quit must return before accepting the close"


assert 'm_refreshButton' not in patient
assert 'm_configureGameButton' not in outline
assert 'connect(csvExport, &QAction::triggered, this, &MeasurementTab::onSaveData);' in measurement
assert 'connect(jsonSave, &QAction::triggered, this, &MeasurementTab::onSaveMeasurementJSON);' in measurement
assert 'connect(csvLoad, &QAction::triggered, this, &MeasurementTab::onLoadData);' in measurement
assert 'connect(jsonLoad, &QAction::triggered, this, &MeasurementTab::onLoadMeasurementJSON);' in measurement
assert 'csvExport->setShortcutContext(Qt::WidgetWithChildrenShortcut);' in measurement
assert 'm_btnFileLoad->setEnabled(false);' in measurement
assert 'm_btnFileLoad->setEnabled(true);' in measurement

# The chooser must offer the same format as the associated importer.
for handler, end, choice_filter, importer in (
    ("onLoadData", "void MeasurementTab::onSaveMeasurementJSON", "Pliki CSV (*.csv)", "importFromCSV"),
    ("onLoadMeasurementJSON", "bool MeasurementTab::exportToCSV", "Pliki JSON (*.json)", "importFromJSON"),
):
    body = measurement[measurement.index(f"void MeasurementTab::{handler}()"):
                       measurement.index(end)]
    picker = body.index("QFileDialog::getOpenFileName")
    cancel = body.index("if (filename.isEmpty()")
    run_import = body.index(f"{importer}(filename)")
    assert picker < cancel < run_import and f'tr("{choice_filter}")' in body[picker:cancel], (
        f"{handler}: dialog format and importer must agree, with cancellation checked first"
    )

# The unit label gives keyboard access to the existing combo, not a second control.
assert 'auto* unitLabel = new QLabel(tr("&Jednostka:"), viewSettings);' in measurement
assert 'unitLabel->setBuddy(m_unitSelector);' in measurement
unit_choices = measurement[measurement.index("void MeasurementTab::updateUnitSelection()"):
                           measurement.index("void MeasurementTab::setCurrentUnit(")]
unit_description = "m_unitSelector->setAccessibleDescription(m_unitSelector->toolTip());"
assert measurement.count(unit_description) == 2 and unit_description in unit_choices, (
    "the initial unit hint and its lock-state updates must be accessible"
)
reset_request = measurement[measurement.index("void MeasurementTab::requestResetSession()"):measurement.index("void MeasurementTab::resetSession()")]
assert reset_request.index("if (m_isMeasuring)") < reset_request.index("gui::confirmDestructiveAction") < reset_request.index("resetSession();")
assert 'm_resetConfirmationActive' in reset_request
assert 'patient != m_patientId' in reset_request
assert 'session != m_activeSessionId' in reset_request
confirmation = read("include/gui/ConfirmationDialog.hpp")
assert 'dialog.setDefaultButton(QMessageBox::No);' in confirmation
assert 'dialog.setEscapeButton(QMessageBox::No);' in confirmation
csv_import = measurement[measurement.index("bool MeasurementTab::importFromCSV("):measurement.index("bool MeasurementTab::exportToJSON(")]
assert csv_import.index("if (m_isMeasuring)") < csv_import.index("if (hasSessionContent())") < csv_import.index("measurementcsv::parse(") < csv_import.index("resetSession();")
assert 'm_patientId =' not in csv_import
assert 'm_completedSeriesStats = std::move(staged);' in csv_import

# The file dialog yields control. Check the original context again before exporting.
measurement_save = measurement.split("void MeasurementTab::onSaveData()", 1)[1]
measurement_save = measurement_save.split("\n}\n", 1)[0]
capture_context = measurement_save.index("const QString patient = m_patientId;")
choose_file = measurement_save.index("QFileDialog::getSaveFileName")
required_guard = "if (filename.isEmpty() || m_isMeasuring || patient != m_patientId) return;"
assert required_guard in measurement_save, "measurement CSV export must recheck the context"
recheck_context = measurement_save.index(required_guard)
assert capture_context < choose_file < recheck_context < measurement_save.index("exportToCSV(filename);")
# A statistics CSV must contain at least one result, even after the dialog.
require_statistics = "if (!requireStatistics()) return;"
assert require_statistics in measurement_save[:choose_file]
assert require_statistics in measurement_save[recheck_context:measurement_save.index("exportToCSV(filename);")]
assert "return !series.reps.isEmpty();" in measurement_save

csv_export = measurement[measurement.index("bool MeasurementTab::exportToCSV("):measurement.index("bool MeasurementTab::importFromCSV(")]
assert csv_export.index("QSaveFile file(filename);") < csv_export.index("out.flush();") < csv_export.index("file.commit()") < csv_export.index('QMessageBox::information')
assert 'file.setDirectWriteFallback(false);' in csv_export
json_import = measurement[measurement.index("bool MeasurementTab::importFromJSON("):measurement.index("void MeasurementTab::showCurrentMeasurementData()")]
assert json_import.index("session.patientId != m_patientId") < json_import.index("m_patientSessions.append(session);")
assert 'settings.setValue("navigation/theme", m_navigationTheme);' in main
assert 'settings.value("navigation/theme", QStringLiteral("light"))' in main
assert 'm_navigationDensityCombo->setCurrentIndex(m_navigationDensityCombo->findData(m_comfortableNavigation));' in main, "restore density by saved value, not by position"
assert 'm_navigationThemeCombo->setCurrentIndex(m_navigationThemeCombo->findData(m_navigationTheme));' in main
settings_dialog = main[main.index("void MainWindow::showSettingsDialog()"):main.index("void MainWindow::createGameArea()")]
assert 'm_navigationDensityCombo->setAccessibleDescription(tr("Zmienia tylko rozmiar elementów nawigacji, nie ustawienia pomiaru."));' in settings_dialog, "density scope description"
assert 'm_navigationThemeCombo->setAccessibleDescription(tr("Zmienia motyw menu, głównych kart i pulpitu, nie kolory wykresów."));' in settings_dialog, "theme scope description"
# Reopening the settings command must keep edits in the already visible dialog.
visible_settings = settings_dialog.split("if (m_settingsWidget && m_settingsWidget->isVisible()) {", 1)
assert len(visible_settings) == 2, "visible settings need a separate reopen path"
reuse = visible_settings[1].split("}", 1)[0]
assert "m_settingsWidget->raise();" in reuse and "m_settingsWidget->activateWindow();" in reuse
assert "return;" in reuse, "reopening the visible settings must not reload draft values"
assert settings_dialog.index("return;") < settings_dialog.index("m_navigationDensityCombo->setCurrentIndex(")

assert 'tr("&Rozmiar menu i kart:")' in settings_dialog, "Alt+R must target navigation density"
assert 'label->setBuddy(m_navigationDensityCombo);' in settings_dialog
assert 'tr("&Motyw menu i pulpitu:")' in settings_dialog, "Alt+M must target navigation theme"
assert 'themeLabel->setBuddy(m_navigationThemeCombo);' in settings_dialog
assert re.search(r"^\s*label->setBuddy\(m_navigationDensityCombo\);\s*\n\s*label->setWordWrap\(true\);", settings_dialog, re.M), "density label must wrap"
assert re.search(r"^\s*themeLabel->setBuddy\(m_navigationThemeCombo\);\s*\n\s*themeLabel->setWordWrap\(true\);", settings_dialog, re.M), "theme label must wrap"
assert 'buttons->button(QDialogButtonBox::Cancel)->setAccessibleDescription(tr("Zamknij ustawienia. Niezastosowane zmiany nie zostaną zapisane."));' in settings_dialog, "Cancel must describe what happens to unapplied preferences"

# Draft preferences must not write or apply values until Zastosuj is accepted.
accepted_begin = settings_dialog.index("connect(buttons, &QDialogButtonBox::accepted")
rejected_begin = settings_dialog.index("connect(buttons, &QDialogButtonBox::rejected")
accepted_settings = settings_dialog[accepted_begin:rejected_begin]
outside_acceptance = settings_dialog[:accepted_begin] + settings_dialog[rejected_begin:]
for key in ("navigation/comfortable", "navigation/theme", "devices/autoScanPorts"):
    assignment = f'settings.setValue("{key}",'
    assert accepted_settings.count(assignment) == 1, f"{key} must be saved once on acceptance"
    assert assignment not in outside_acceptance, f"{key} must not be saved by opening or cancelling"
for call in ("applyNavigationStyle(", "applyDeviceDiscoveryPreference("):
    assert accepted_settings.count(call) == 1
    assert call not in outside_acceptance, f"{call} must not apply draft preferences"
assert "m_settingsWidget->accept();" in accepted_settings
assert "&QDialog::reject" in outside_acceptance


palette_handler = main[main.index("void MainWindow::changeEvent("):
                       main.index("void MainWindow::showSettingsDialog(")]
assert re.search(
    r'if\s*\(event->type\(\)\s*==\s*QEvent::ApplicationPaletteChange\s*&&\s*'
    r'm_navigationTheme\s*==\s*QStringLiteral\("system"\)\)\s*'
    r'applyNavigationStyle\(m_comfortableNavigation\);',
    palette_handler,
), "palette changes must honor the system theme and retain the applied navigation density"
assert 'navigation::styleSheet(comfortable, dark)' in main
assert 'QIcon::fromTheme(themeName, standard)' in navigation_style
assert 'QWidget#navigationDashboard' in navigation_style
assert 'QTabBar#mainNavigationBar' in navigation_style
assert 'm_tabWidget->tabBar()->setAccessibleName(tr("Główna nawigacja"));' in main, "the main tab bar needs a distinct accessible name"
assert 'QPushButton[buttonRole=' in navigation_style
# Shared semantic action styles: preserve command ownership and explicit states.
assert 'enum class ButtonRole { Primary, Secondary, Stop, Destructive }' in navigation_style
assert 'button.property("buttonRole").toString() == name' in navigation_style
assert 'button.style()->unpolish(&button);' in navigation_style
assert 'button.style()->polish(&button);' in navigation_style
assert 'Qt::ToolButtonTextBesideIcon' in navigation_style
assert 'm_btnStartStop->setStyleSheet(' not in measurement
assert 'm_btnStartStop->setStyleSheet(' not in training
for card in (patient, measurement, training, outline, debug):
    assert '#include "gui/NavigationStyle.hpp"' in card
    assert 'ButtonRole::Secondary' in card
    assert 'ButtonRole::Destructive' in card
assert 'ButtonRole::Stop' in measurement and 'ButtonRole::Stop' in training and 'ButtonRole::Stop' in outline

# Outline graph presentation is a per-user preference, not shared defaults.
outline_pref_read = outline[outline.index("QSettings viewPreferences("):
                            outline.index("m_forceGraph->setShowGrid(gridCheck->isChecked());")]
outline_pref_write = outline[outline.index("auto savePresentation ="):
                             outline.index("connect(gridCheck, &QCheckBox::toggled, m_forceGraph")]
outline_scope = (
    '(QSettings::IniFormat, QSettings::UserScope, '
    'QStringLiteral("Biofeedback"), QStringLiteral("OutlineTab"));'
)
for statement in (outline_pref_read, outline_pref_write):
    assert outline_scope in " ".join(statement.split()), (
        "outline graph must read and write the same user-scoped preferences"
    )
no_fallback = outline_pref_read.find("viewPreferences.setFallbacksEnabled(false);")
first_read = outline_pref_read.find("viewPreferences.value(")
assert 0 <= no_fallback < first_read, "outline graph must disable fallbacks before reading preferences"


# A missing or invalid reading is not a calibrated zero, and a previous
# session/device reading must not be presented as the new session's sample.
reading = main[main.index("void MainWindow::updateWeightDisplay("):
               main.index("void MainWindow::updateConnectionStatus(")]
assert 'if (!m_dashboardForceValue) return;' in reading
assert reading.index('if (!std::isfinite(value))') < reading.index('QString("%1 ADC")')
assert 'm_dashboardForceValue->setText(tr("Brak próbki"));' in reading
assert 'QString("%1 N").arg(value, 0, \'f\', 2)' in reading
connection = main[main.index("void MainWindow::updateConnectionStatus("):
                  main.index("void MainWindow::startDataCollection(")]
assert 'if (!connected) {' in connection
assert connection.index('if (!connected) {') < connection.index('m_dashboardForceValue->setText(tr("Brak próbki"));') < connection.index('pauseGameForSignalLoss();')
start = main[main.index('connect(m_measurementTab, &tab::MeasurementTab::measurementStarted,'):
             main.index('connect(m_measurementTab, &tab::MeasurementTab::measurementStopped,')]
assert 'm_dashboardForceValue->setText(tr("Brak próbki"));' in start
assert 'makeDashboardCard(tr("OSTATNI ODCZYT"), tr("Brak próbki"),' in main
assert 'tr("Ostatnia próbka modułu pomiarów")' in main
assert 'tr("Stan rejestracji sesji")' in main
assert 'detailLabel->setWordWrap(true);' in main


# The Diagnostics view restores its own auto-scroll preference before wiring persistence.
scroll_restore = 'm_autoScroll = settings.value(QStringLiteral("view/autoScroll"), true).toBool();'
scroll_check = "m_chkAutoScroll->setChecked(m_autoScroll);"
scroll_connect = "connect(m_chkAutoScroll, &QCheckBox::toggled, this, &DebugTab::onAutoScrollToggled);"
restore_at, check_at, connect_at = map(debug.find, (scroll_restore, scroll_check, scroll_connect))
assert 0 <= restore_at < check_at < connect_at, "restore diagnostic scrolling before connecting its save handler"
scroll_handler = debug[debug.index("void DebugTab::onAutoScrollToggled("):
                       debug.index("void DebugTab::onFilterTypeChanged(")]
scroll_key = 'settings.setValue(QStringLiteral("view/autoScroll"), checked);'
assert scroll_handler.count("settings.setValue(") == 1 and scroll_key in scroll_handler, (
    "the Diagnostics auto-scroll toggle must save only its own preference"
)


# All hardware connection indicators share text and theme-aware styling.
assert 'inline void setConnectionState(QWidget& label, bool connected)' in navigation_style
assert 'label.property("connectionState").toString() == state' in navigation_style
assert 'label.setProperty("connectionState", state);' in navigation_style
assert 'label.style()->unpolish(&label);' in navigation_style
assert 'label.style()->polish(&label);' in navigation_style
assert r'QLabel[connectionState=\"connected\"]' in navigation_style
assert r'QLabel[connectionState=\"disconnected\"]' in navigation_style
assert r'QLabel#dashboardValue[connectionState=\"connected\"]' in navigation_style
assert r'QLabel#dashboardValue[connectionState=\"disconnected\"]' in navigation_style
assert 'm_statusLabel->setStyleSheet(' not in main
assert 'm_lblConnectionStatus->setStyleSheet(' not in debug
assert 'navigation::setConnectionState(*m_statusLabel, false);' in main
assert 'navigation::setConnectionState(*m_dashboardConnectionValue, false);' in main
assert 'navigation::setConnectionState(*m_statusLabel, connected);' in main
assert 'navigation::setConnectionState(*m_dashboardConnectionValue, connected);' in main
assert 'navigation::setConnectionState(*m_lblConnectionStatus, false);' in debug
assert 'navigation::setConnectionState(*m_lblConnectionStatus, connected);' in debug
assert '🟢 Połączony' not in debug and '🔴 Rozłączony' not in debug
# Closing the Diagnostic export dialog without a path is not a write request.
diagnostic_export = debug[debug.index("void DebugTab::onExportButtonClicked("):
                          debug.index("void DebugTab::onAutoScrollToggled(")]
# Ignore whole-line comments before checking the two early exits and final write.
diagnostic_export = " ".join(line.strip() for line in diagnostic_export.splitlines()
                             if not line.lstrip().startswith("//"))
diagnostic_export = " ".join(diagnostic_export.split())
assert "QFileDialog::getSaveFileName(this," in diagnostic_export.replace("( ", "("), "Diagnostic export needs its owning tab"
assert diagnostic_export.count("exportLogsToFile(") == 1
import re
assert re.search(
    r"if \(filename\.isEmpty\(\)\) \{ return; \} "
    r"if \(m_visibleCount == 0\) \{ [^{}]*return; \} "
    r"exportLogsToFile\(filename\); \}$", diagnostic_export
), "cancelling Diagnostic export or an empty visible log must not call the file writer"
assert "QMessageBox::information(" in diagnostic_export, (
    "a log that becomes empty during the file picker needs an explanatory message"
)


# Check the actual color pairs selected by the stylesheet.
import re
def luminance(color):
    channels = [int(color[i:i + 2], 16) / 255 for i in (1, 3, 5)]
    linear = [v / 12.92 if v <= .04045 else ((v + .055) / 1.055) ** 2.4 for v in channels]
    return sum(v * w for v, w in zip(linear, (.2126, .7152, .0722)))
def contrast(a, b):
    hi, lo = sorted((luminance(a), luminance(b)), reverse=True)
    return (hi + .05) / (lo + .05)
def colors(token):
    pattern = r'navigation\.replace\(QStringLiteral\("@' + token + r'@"\), dark \? QStringLiteral\("(#[0-9a-f]{6})"\) : QStringLiteral\("(#[0-9a-f]{6})"\)\);'
    return re.search(pattern, navigation_style).groups()
for state in ("connected", "disconnected"):
    for fg, bg in zip(colors(state + "Text"), colors(state + "Bg")):
        assert contrast(fg, bg) >= 4.5, (state, fg, bg)


# Changing the display mode from the Desktop menu must not switch tabs.
fullscreen_handler = re.search(
    r"connect\(m_actionFullscreen,\s*&QAction::toggled,\s*this,\s*\[this\]\(bool enabled\)\s*\{([^}]+)\}\);",
    menu,
)
assert fullscreen_handler is not None, "fullscreen needs its checked-state handler"
assert re.fullmatch(
    r"\s*if\s*\(enabled\)\s*showFullScreen\(\);\s*else\s*showNormal\(\);\s*",
    fullscreen_handler.group(1),
), "fullscreen must enter or leave full screen without changing the open tab"


# The plotted clock and displayed time labels must agree, and the newest
# reading must stay inside the plot even at the rightmost sample.
y_ticks = graph[graph.index("// Wartości na osi Y"):graph.index("// Wartości na osi X (czas)")]
assert "m_yAxisTickMin != m_yMin || m_yAxisTickMax != m_yMax" in y_ticks, (
    "changed axis bounds must invalidate cached tick labels"
)
assert (y_ticks.index("m_yAxisTickMax = m_yMax;") < y_ticks.index("area.top()")
        < y_ticks.index("painter.drawText(")), "tick positions must be recalculated outside label caching"
graph_labels = graph[graph.index("void GraphWidget::drawLabels("):
                     graph.index("void GraphWidget::drawCurrentValue(")]
graph_value = graph[graph.index("void GraphWidget::drawCurrentValue("):
                    graph.index("QPointF GraphWidget::dataToScreen(")]
assert 'const QDateTime now = m_renderNow;' in graph_labels
assert 'horizontalAdvance(QStringLiteral("00:00:00"))' in graph_labels
assert 'qBound(0.0, x - labelWidth / 2.0, width() - labelWidth)' in graph_labels
assert 'labelLeft < previousRight + 4.0' in graph_labels
# Invisible X-axis ticks must not perform clock conversion or text formatting.
x_ticks = graph_labels[graph_labels.index("int timeSteps = 6;"):]
assert (x_ticks.index("labelLeft < previousRight + 4.0") < x_ticks.index("continue;")
        < x_ticks.index("now.addSecs(seconds).time().toString") < x_ticks.index("painter.drawText(")), (
    "Format time labels only after deciding that the tick fits"
)
assert 'elidedText(m_title, Qt::ElideRight' in graph_labels
assert 'm_yLabel + QStringLiteral(" [") + m_unit + QStringLiteral("]")' in graph_labels
assert 'qBound(area.left(), left, area.right() - labelWidth)' in graph_value
assert 'qBound(area.top(), top, area.bottom() - labelHeight)' in graph_value
assert 'painter.setBrush(m_bgColor);' in graph_value
assert 'painter.setPen(m_textColor);' in graph_value
assert 'std::abs(last.value) < 0.01' in graph_value


# The port discovery checkbox keeps its mnemonic and its accessible scope.
assert 'm_autoScanPortsCheck = new QCheckBox(tr("Automaty&cznie odświeżaj porty USB"), devices);' in settings_dialog, "Alt+C must toggle automatic discovery"
# The port discovery checkbox exposes the same scope as the visible help text.
discovery = settings_dialog[settings_dialog.index('QStringLiteral("deviceAutoScan")'):
                            settings_dialog.index("auto* baudLabel")]
assert 'm_autoScanPortsCheck->setAccessibleDescription(deviceDiscoveryDescription);' in discovery
assert 'new QLabel(deviceDiscoveryDescription, devices)' in discovery
assert 'nie nawiązuje połączenia automatycznie' in discovery
assert "baudLabel->setWordWrap(true);" in settings_dialog, "fixed protocol information should wrap in program settings"


# Dynamic action names and hints must track the visible text at every transition.
import re
assert len(re.findall(r'(?:m_btnStartStop = new QPushButton\("Start", this\);|m_btnStartStop->setText\("Start"\);)\s*m_btnStartStop->setAccessibleName\(tr\("Rozpocznij trening"\)\);\s*m_btnStartStop->setToolTip\(tr\("Rozpocznij trening według bieżącego planu\."\)\);', training)) == training.count('m_btnStartStop->setText("Start");') + training.count('m_btnStartStop = new QPushButton("Start", this);')
assert len(re.findall(r'(?:m_btnStartStop = new QPushButton\("Stop", this\);|m_btnStartStop->setText\("Stop"\);)\s*m_btnStartStop->setAccessibleName\(tr\("Zakończ trening"\)\);\s*m_btnStartStop->setToolTip\(tr\("Zakończ bieżący trening i zachowaj zarejestrowane wyniki\."\)\);', training)) == training.count('m_btnStartStop->setText("Stop");') + training.count('m_btnStartStop = new QPushButton("Stop", this);')
assert len(re.findall(r'(?:m_btnPauseResume = new QPushButton\("Pauza", this\);|m_btnPauseResume->setText\("Pauza"\);)\s*m_btnPauseResume->setAccessibleName\(tr\("Wstrzymaj trening"\)\);\s*m_btnPauseResume->setToolTip\(tr\("Wstrzymaj trening bez kończenia sesji\."\)\);', training)) == training.count('m_btnPauseResume->setText("Pauza");') + training.count('m_btnPauseResume = new QPushButton("Pauza", this);')
assert len(re.findall(r'(?:m_btnPauseResume = new QPushButton\("Wznów", this\);|m_btnPauseResume->setText\("Wznów"\);)\s*m_btnPauseResume->setAccessibleName\(tr\("Wznów trening"\)\);\s*m_btnPauseResume->setToolTip\(tr\("Wznów wstrzymaną sesję po sprawdzeniu gotowości czujnika\."\)\);', training)) == training.count('m_btnPauseResume->setText("Wznów");') + training.count('m_btnPauseResume = new QPushButton("Wznów", this);')

assert 'QLabel* deviceHeading = new QLabel(tr("Połączenie z urzą&dzeniem"), dashboard);' in main, "the dashboard port picker needs a keyboard mnemonic"
assert 'deviceHeading->setBuddy(m_devicePortCombo);' in main


# Of the four global actions, only fullscreen represents an on/off state.
import re
checkable = re.findall(r"\b(m_action\w+)->setCheckable\(\s*true\s*\)", menu)
assert checkable == ["m_actionFullscreen"], "only fullscreen may be a toggle in the desktop menu"

# A keyboard shortcut and a click both activate the same QAction; neither
# should dispatch the command twice through duplicated signal connections.
for action, signal in (
    ("m_actionConfig", "triggered"),
    ("m_actionExit", "triggered"),
    ("m_actionAbout", "triggered"),
    ("m_actionFullscreen", "toggled"),
):
    connections = re.findall(rf"\bconnect\(\s*{action}\s*,\s*&QAction::(\w+)", main)
    assert connections == [signal], f"{action}: expected one {signal} connection, got {connections}"

expected_tab_order = [
    "dashboard", "m_patientTab", "m_measurementTab",
    "m_outlineTab", "m_trainingTab", "m_debugTab",
]
assert re.findall(r"m_tabWidget->addTab\((\w+),", main) == expected_tab_order, (
    "main tab insertion order changed"
)

theme_ids = re.findall(r'm_navigationThemeCombo->addItem\(tr\("[^"]+"\), QStringLiteral\("([^"]+)"\)\);', settings_dialog)
assert set(theme_ids) == {"light", "dark", "system"} and len(theme_ids) == 3
assert 'navigation::normalizedTheme(m_navigationThemeCombo->currentData().toString())' in settings_dialog, (
    "theme persistence must use stable option data, not translated labels"
)

# Serial settings expose the discovery preference, not the fixed wire protocol.
assert re.search(r'auto\*\s+baudLabel\s*=\s*new QLabel\([^;]*\bDefaultBaudRate\b', settings_dialog), (
    "the fixed protocol speed must be displayed with a read-only label"
)
assert 'deviceLayout->addWidget(baudLabel);' in settings_dialog

print("desktop_presentation_regression: PASS")


# Program settings can remain open while the user works in a card.
assert 'm_settingsWidget = new QDialog(this);' in settings_dialog, "settings retain a parent window"
assert 'm_settingsWidget->setModal(false);' in settings_dialog, "settings must stay non-modal"
assert 'm_settingsWidget->show();' in settings_dialog, "settings open without blocking the main window"
assert not re.search(r'm_settingsWidget->(?:exec|setWindowModality)\s*\(', settings_dialog), (
    "settings must not enter a modal event loop or override their modality"
)


# Expiry to a singleton or empty buffer restores the chronological fast path.
prune_graph = graph[graph.index("void GraphWidget::pruneOldData()"):
                    graph.index("void GraphWidget::invalidateRemovedExtremum(")]
assert prune_graph.index("m_dataPoints.erase(newEnd, m_dataPoints.end());") < prune_graph.index("if (m_dataPoints.size() <= 1) m_timestampsMonotonic = true;") < prune_graph.index("++m_dataRevision;")


# Do not refresh and reorder choices while the operator is using the port popup.
scan_tick = main.split("connect(m_serialScanTimer, &QTimer::timeout", 1)[1].split("\n    });", 1)[0]
scan_guard = re.search(r"if\s*\((.*?)\)\s*return\s*;", scan_tick, re.S)
assert scan_guard and "m_devicePortCombo->view()->isVisible()" in scan_guard.group(1), (
    "automatic port discovery must leave the open selection popup untouched"
)
assert "refreshSerialPorts();" in scan_tick[scan_guard.end():]
