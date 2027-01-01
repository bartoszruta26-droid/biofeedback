#include "tab/TrainingTab.hpp"
#include "tab/TrainingAnalyticsWidget.hpp"

#include <QApplication>
#include <QEvent>
#include <QDir>
#include <QDebug>
#include <QMessageBox>
#include <QProcess>
#include <QTemporaryDir>
#include <QTimer>
#include <QLabel>
#include <QToolButton>
#include <QMenu>
#include <QAction>
#include <QProgressBar>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QTextStream>

#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cmath>
#include <cstdlib>
#include <QThread>
#ifdef Q_OS_LINUX
#include <fcntl.h>
#include <unistd.h>
#endif

namespace tab {
class TrainingTabProcessRestartRegression {
public:
    static int child(int argc, char** argv)
    {
        QApplication app(argc, argv);
        if (argc != 3) return 90;
        const QString mode = QString::fromLocal8Bit(argv[1]);
        const QString root = QString::fromLocal8Bit(argv[2]);
        if (!QDir().mkpath(root)) return 91;

        if (mode == "--validate-queue-quality") return validateQueueQuality(root);
        if (mode == "--validate-queue-loss") return validateQueueLoss();
        if (mode == "--validate-csv-metric") return validateCsvMetric(root);
        if (mode == "--validate-plan-limits") return validatePlanLimits(root);
        if (mode == "--validate-menu-ownership") return validateMenuOwnership();
        if (mode == "--validate-progress-repaint") return validateProgressRepaint();
        if (mode == "--validate-game-signal-loss") return validateGameSignalLoss(root);
        if (mode == "--validate-force-freshness") return validateForceFreshness(root);
        if (mode == "--validate-sensor-resume") return validateSensorResume(root);
        if (mode == "--seed-active") return seedActive(root);
        if (mode == "--verify-active") return verifyActive(root);
        if (mode == "--verify-rest" || mode == "--verify-rest-again")
            return verifyRest(root);
        return 92;
    }

private:
    class SignalLossGame final : public games::GameEngine {
    public:
        using GameEngine::GameEngine;
        QString gameName() const override { return QStringLiteral("SignalLossRegression"); }
        int delivered{0};
    protected:
        void initialize() override {}
        void update(double) override {}
        void render(QPainter&) override {}
        bool handleInput(double) override { ++delivered; return true; }
    };

    static int validateProgressRepaint()
    {
        class PaintCounter final : public QObject {
        public:
            int paints{0};
            bool eventFilter(QObject* object, QEvent* event) override
            {
                if (event->type() == QEvent::Paint) ++paints;
                return QObject::eventFilter(object, event);
            }
        };
        TrainingProgressWidget progress;
        PaintCounter counter;
        progress.installEventFilter(&counter);
        progress.resize(800, 300);
        progress.show();
        QApplication::processEvents();
        QCoreApplication::sendPostedEvents(&progress, QEvent::UpdateRequest);
        const auto verify = [&](auto setter) {
            const int before = counter.paints;
            setter();
            QCoreApplication::sendPostedEvents(&progress, QEvent::UpdateRequest);
            assert(counter.paints > before);
            const int changed = counter.paints;
            setter();
            QCoreApplication::sendPostedEvents(&progress, QEvent::UpdateRequest);
            assert(counter.paints == changed);
        };
        verify([&] { progress.setCurrentExercise(1, 3); });
        assert(progress.m_exerciseLabel == QStringLiteral("Ćwiczenie 2/3"));
        assert(progress.m_seriesLabel == QStringLiteral("Seria —/0"));
        assert(progress.m_repLabel == QStringLiteral("Powtórzenie —/0"));
        verify([&] { progress.setCurrentExercise(1, 4); });
        assert(progress.m_exerciseLabel == QStringLiteral("Ćwiczenie 2/4"));
        verify([&] { progress.setCurrentSeries(1, 2); });
        assert(progress.m_seriesLabel == QStringLiteral("Seria 2/2"));
        verify([&] { progress.setCurrentRep(2, 8); });
        assert(progress.m_repLabel == QStringLiteral("Powtórzenie 3/8"));
        verify([&] { progress.setTargetForce(25.0); });
        verify([&] { progress.setSessionTime(12); });
        // Equal force at a new timestamp is still a new trace point.
        progress.setCurrentForce(10.0, 1000000000ULL);
        progress.setCurrentForce(10.0, 1010000000ULL);
        assert(progress.m_forceHistory.size() == 2);
        progress.removeEventFilter(&counter);
        return 0;
    }

    static int validateMenuOwnership()
    {
        tab::TrainingTab training;
        auto* planFiles = training.findChild<QToolButton*>(QStringLiteral("trainingPlanFiles"));
        auto* results = training.findChild<QPushButton*>(QStringLiteral("trainingExportResults"));
        assert(planFiles && results && planFiles->menu());
        assert(training.m_configBox->isAncestorOf(planFiles));
        assert(!training.m_configBox->isAncestorOf(results));
        assert(planFiles->popupMode() == QToolButton::InstantPopup);
        assert(planFiles->toolButtonStyle() == Qt::ToolButtonTextBesideIcon);
        assert(results->property("buttonRole").toString() == "secondary");
        assert(training.m_btnStartStop->property("buttonRole").toString() == "primary");
        assert(training.m_btnRemoveExercise->property("buttonRole").toString() == "destructive");
        assert(training.m_btnAddExercise->accessibleName() == QStringLiteral("Dodaj ćwiczenie do planu"));
        assert(training.m_btnRemoveExercise->accessibleName() == QStringLiteral("Usuń wybrane ćwiczenie z planu"));
        const auto actions = planFiles->menu()->actions();
        assert(actions.size() == 2);
        assert(actions.at(0)->objectName() == QStringLiteral("trainingImportPlan"));
        assert(actions.at(1)->objectName() == QStringLiteral("trainingExportPlan"));
        assert(planFiles->isEnabled() && results->isEnabled());
        training.m_configBox->setEnabled(false);
        assert(!planFiles->isEnabled() && results->isEnabled());
        training.m_configBox->setEnabled(true);
        assert(planFiles->isEnabled());

        // UI disabling must not be the only guard on public plan commands.
        for (const auto& exercise : plan()) training.addExercise(exercise);
        training.setCurrentExerciseIndex(1);
        using biofeedback::training::SessionState;
        for (const auto state : {SessionState::Active, SessionState::Paused, SessionState::Resting}) {
            assert(training.m_stateMachine.restore(state));
            training.removeExercise(0);
            training.clearPlan();
            training.setCurrentExerciseIndex(0);
            assert(training.m_stateMachine.state() == state);
            assert(training.getExercisePlan().size() == 2);
            assert(training.getExercisePlan().at(0).name == QStringLiteral("Grip A"));
            assert(training.getExercisePlan().at(1).name == QStringLiteral("Grip B"));
            assert(training.m_exerciseStats.size() == 2);
            assert(training.m_currentExerciseIndex == 1);
            assert(training.m_exerciseSelector->currentIndex() == 1);
        }
        assert(training.m_stateMachine.restore(SessionState::Idle));
        training.setCurrentExerciseIndex(0);
        assert(training.m_currentExerciseIndex == 0);
        training.removeExercise(1);
        assert(training.getExercisePlan().size() == 1);
        training.clearPlan();
        assert(training.getExercisePlan().isEmpty());
        assert(training.m_exerciseStats.isEmpty());
        assert(training.m_lblTargetForce->text() == QStringLiteral("—"));

        auto first = plan().at(0);
        auto second = plan().at(1);
        first.targetForce = 25.0;
        second.targetForce = 75.0;
        training.addExercise(first);
        training.addExercise(second);
        assert(training.m_currentExerciseIndex == 0);
        assert(training.m_lblTargetForce->text() == QStringLiteral("25.0 N"));
        // Simulate ordinary selection rather than using the public setter.
        training.m_exerciseSelector->setCurrentIndex(1);
        assert(training.m_currentExerciseIndex == 1);
        assert(training.m_lblTargetForce->text() == QStringLiteral("75.0 N"));
        assert(training.m_targetForceSpin->value() == 75.0);
        training.removeExercise(0);
        assert(training.m_exerciseSelector->currentIndex() == 0);
        assert(training.m_currentExerciseIndex == 0);
        assert(training.m_lblTargetForce->text() == QStringLiteral("75.0 N"));
        training.addExercise(first);
        training.removeExercise(0); // replacement can keep numeric index 0
        assert(training.m_currentExerciseIndex == 0);
        assert(training.m_lblTargetForce->text() == QStringLiteral("25.0 N"));
        assert(training.m_targetForceSpin->value() == 25.0);
        training.removeExercise(0);
        assert(training.m_exerciseSelector->currentIndex() == -1);
        assert(training.m_lblTargetForce->text() == QStringLiteral("—"));
        return 0;
    }

    static int validateGameSignalLoss(const QString& root)
    {
        for (const bool invalidFrame : {false, true}) {
            tab::TrainingTab training;
            training.addExercise(plan()[0]);
            training.m_analyticsWidget->setHistoryFilePath(QDir(root).filePath(
                invalidFrame ? QStringLiteral("invalid-game-force.json")
                             : QStringLiteral("expired-game-force.json")));
            assert(training.m_analyticsWidget->beginSession());
            using biofeedback::training::SessionState;
            assert(training.m_stateMachine.restore(SessionState::Active));
            training.m_sessionClock.start();
            training.m_currentExerciseIndex = 0;
            training.setSensorCalibrationReady(true);
            auto* game = new SignalLossGame(&training);
            training.m_currentGame = game;
            game->start();

            biofeedback::measurement::MeasurementEngine engine;
            biofeedback::measurement::MeasurementInput input;
            input.hasTimestamp = input.sensorValid = true;
            input.unit = "N";
            input.source = "synthetic-game-signal";
            input.value = 25.0;
            input.deviceTimestampMs = 100;
            training.onMeasurementSample(engine.ingest(input));
            training.refreshLiveUi();
            if (game->delivered != 1 || game->isPaused()) return 1;

            if (invalidFrame) {
                input.sensorValid = false;
                input.deviceTimestampMs += 12;
                training.onMeasurementSample(engine.ingest(input));
            } else {
                // Use the existing 250 ms host freshness policy.
                QThread::msleep(350);
                training.expireLiveForceIfStale();
            }
            if (!game->isPaused() || !training.isTrainingPaused() ||
                training.m_lblCurrentForce->text() != QStringLiteral("—") ||
                training.m_repetitionDetector.isActive()) {
                qCritical() << "BF-082: game or training continued after loss of valid force";
                training.stopTraining(false);
                return 1;
            }
            input.sensorValid = true;
            input.deviceTimestampMs += 12;
            training.onMeasurementSample(engine.ingest(input));
            training.refreshLiveUi();
            if (!game->isPaused() || game->delivered != 1 || !training.isTrainingPaused())
                return 1;
            training.stopTraining(false);
        }

        // Initial no-input deadline also applies to ordinary exercises with
        // no game. A game must pause through the same session owner.
        for (const bool withGame : {false, true}) {
            tab::TrainingTab training;
            training.addExercise(plan()[0]);
            training.m_analyticsWidget->setHistoryFilePath(QDir(root).filePath(
                withGame ? QStringLiteral("initial-game.json") : QStringLiteral("initial-exercise.json")));
            assert(training.m_analyticsWidget->beginSession());
            using biofeedback::training::SessionState;
            assert(training.m_stateMachine.restore(SessionState::Active));
            training.m_sessionClock.start();
            training.m_currentExerciseIndex = 0;
            training.setSensorCalibrationReady(true);
            SignalLossGame* game = nullptr;
            if (withGame) {
                game = new SignalLossGame(&training);
                training.m_currentGame = game;
                game->start();
            }
            training.armInitialForceDeadline();
            assert(training.m_forceWaitStartedNs != 0 && training.m_forceExpiryTimer->isActive());
            assert(training.m_lastForceSampleNs == 0);
            QThread::msleep(350);
            training.expireLiveForceIfStale();
            assert(training.isTrainingPaused() && training.m_forceWaitStartedNs == 0);
            if (game) assert(game->isPaused() && game->delivered == 0);
            training.stopTraining(false);
        }
        return 0;
    }

    static int validateQueueQuality(const QString& root)
    {
        tab::TrainingTab training;
        for (const auto& exercise : plan()) training.addExercise(exercise);
        const auto historyPath = QDir(root).filePath(QStringLiteral("queue-quality.json"));
        training.m_analyticsWidget->setHistoryFilePath(historyPath);
        assert(training.m_analyticsWidget->beginSession());
        training.m_analyticsWidget->setStats(emptyStats(), 12, 9);
        assert(training.m_stateMachine.restore(biofeedback::training::SessionState::Paused,
            biofeedback::training::SessionState::Active));
        training.m_sessionClock.start();
        training.m_currentExerciseIndex = 0;
        training.m_currentSeriesIndex = 0;
        training.m_currentRepIndex = 0;

        biofeedback::measurement::MeasurementSample sample;
        for (std::uint64_t seq = 1; seq <= 65; ++seq) {
            sample.sequence = seq;
            training.enqueueMeasurementSample(sample);
        }
        training.drainMeasurementSamples();
        auto checkpoint = training.buildExecutionCheckpoint();
        if (checkpoint.value("training_queue_dropped_samples").toString() != QStringLiteral("64")) {
            qCritical() << "BF-078: queue loss not retained in session checkpoint";
            return 1;
        }
        assert(training.saveExecutionCheckpoint());
        assert(training.restoreExecutionCheckpoint(checkpoint));
        assert(training.buildExecutionCheckpoint().value("training_queue_dropped_samples").toString()
               == QStringLiteral("64"));

        // Legacy histories did not record queue loss. Do not invent a
        // measured zero or allow malformed new counters to overwrite state.
        auto legacyCheckpoint = checkpoint;
        legacyCheckpoint.remove("training_queue_dropped_samples");
        legacyCheckpoint.remove("training_queue_loss_known");
        assert(training.restoreExecutionCheckpoint(legacyCheckpoint));
        assert(!training.buildExecutionCheckpoint().value("training_queue_loss_known").toBool());
        assert(training.restoreExecutionCheckpoint(checkpoint));
        for (const auto& malformedCount : {QStringLiteral("-1"),
                QStringLiteral("18446744073709551616"), QStringLiteral("12.5")}) {
            auto malformed = checkpoint;
            malformed.insert("training_queue_dropped_samples", malformedCount);
            assert(!training.restoreExecutionCheckpoint(malformed));
            assert(training.buildExecutionCheckpoint().value("training_queue_dropped_samples").toString()
                   == QStringLiteral("64"));
        }

        // Loss pending in the mailbox at stop must not disappear.
        for (std::uint64_t seq = 66; seq <= 130; ++seq) {
            sample.sequence = seq;
            training.enqueueMeasurementSample(sample);
        }
        training.stopTraining(false);
        QFile file(historyPath);
        assert(file.open(QIODevice::ReadOnly));
        const auto entry = QJsonDocument::fromJson(file.readAll()).array().last().toObject();
        assert(entry.value("execution_state").toObject()
                   .value("training_queue_dropped_samples").toString() == QStringLiteral("128"));
        assert(entry.value("execution_state").toObject()
                   .value("training_queue_loss_known").toBool());
        return 0;
    }

    static int validateQueueLoss()
    {
        tab::TrainingTab training;
        biofeedback::measurement::MeasurementSample sample;
        // Do not process the queued GUI event until checking the mailbox.
        for (std::uint64_t seq = 1; seq <= 64; ++seq) {
            sample.sequence = seq;
            training.enqueueMeasurementSample(sample);
        }
        if (training.m_measurementQueue.size() != 64 || training.m_droppedMeasurementSamples != 0)
            return 1;
        sample.sequence = 65;
        training.enqueueMeasurementSample(sample);
        if (training.m_measurementQueue.size() != 1 ||
            training.m_measurementQueue.front().sequence != 65 ||
            training.m_droppedMeasurementSamples != 64) {
            qCritical() << "BF-077: retained sample counted as dropped";
            return 1;
        }
        for (std::uint64_t seq = 66; seq <= 129; ++seq) {
            sample.sequence = seq;
            training.enqueueMeasurementSample(sample);
        }
        if (training.m_measurementQueue.size() != 1 ||
            training.m_measurementQueue.front().sequence != 129 ||
            training.m_droppedMeasurementSamples != 128) {
            qCritical() << "BF-077: repeated overflow loss accounting mismatch";
            return 1;
        }
        training.drainMeasurementSamples();
        if (!training.m_measurementQueue.empty() || training.m_droppedMeasurementSamples != 0 ||
            training.m_measurementDrainScheduled)
            return 1;
        return 0;
    }

    static QVector<tab::ExerciseStats> emptyStats()
    {
        QVector<tab::ExerciseStats> stats(2);
        stats[0].exerciseName = QStringLiteral("Grip A");
        stats[1].exerciseName = QStringLiteral("Grip B");
        return stats;
    }

    static QVector<tab::TrainingExercise> plan()
    {
        QVector<tab::TrainingExercise> result;
        tab::TrainingExercise first;
        first.name = QStringLiteral("Grip A");
        first.seriesCount = 2;
        first.repsPerSeries = 3;
        first.targetForce = 50.0;
        first.restTime = 12.0;
        first.gameType = QStringLiteral("none");
        result.append(first);
        tab::TrainingExercise second = first;
        second.name = QStringLiteral("Grip B");
        second.seriesCount = 3;
        second.repsPerSeries = 4;
        result.append(second);
        return result;
    }

    static void answerRecoveryPrompt()
    {
        // QMessageBox::question() enters its own event loop. Poll until the
        // modal dialog is actually active instead of assuming a zero-delay
        // callback runs after the dialog has been constructed.
        auto* timer = new QTimer(QApplication::instance());
        QObject::connect(timer, &QTimer::timeout, timer, [timer]() {
            QMessageBox* dialog = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
            if (!dialog) {
                // Offscreen platform plugins do not always expose the modal
                // message box through activeModalWidget(). Search visible
                // top-level widgets as a deterministic fallback.
                for (QWidget* widget : QApplication::topLevelWidgets()) {
                    auto* candidate = qobject_cast<QMessageBox*>(widget);
                    if (candidate && candidate->isVisible()) {
                        dialog = candidate;
                        break;
                    }
                }
            }
            if (!dialog) return;
            timer->stop();
            if (QAbstractButton* yes = dialog->button(QMessageBox::Yes))
                yes->click();
            else
                dialog->done(static_cast<int>(QMessageBox::Yes));
            timer->deleteLater();
        });
        timer->start(10);
    }

    static int validateCsvMetric(const QString& root)
    {
        tab::TrainingTab training;
        training.addExercise(plan()[0]);
        training.m_exerciseStats = emptyStats();
        auto& stats = training.m_exerciseStats[0];
        using biofeedback::training::RepetitionRecord;
        const RepetitionRecord valid{0, 100, 100, 50, 60.0, 30.0, 3, {}};
        auto invalid = valid;
        invalid.peakForceN = 1000000.0;
        invalid.meanForceN = 1000001.0;
        TrainingRepetitionRecord first, second;
        first.seriesIndex = second.seriesIndex = 1;
        first.repetitionIndex = 1;
        second.repetitionIndex = 2;
        first.measurement = valid;
        second.measurement = invalid;
        stats.repetitions.append(first);
        stats.repetitions.append(second);
        stats.series.append(biofeedback::training::summarizeSeries({valid, invalid}, 50.0));
        training.m_currentExerciseIndex = 0;
        training.calculateExerciseStats();
        assert(stats.completedReps == 1 && stats.repetitions.size() == 2);
        assert(stats.avgPeakForce == 60.0 && stats.maxPeakForce == 60.0);
        assert(std::abs(stats.avgReactionTime - 0.05) < 1e-9);

        // BF-096: persisted/cached series summaries must not override validated
        // repetition records in either export format.
        stats.series[0].averagePeakForceN = 1000000.0;
        stats.series[0].maximumPeakForceN = 1000000.0;
        stats.series[0].excludedRepetitionCount = 0;
        stats.series[0].targetAchievementPercent = 0.0;
        stats.series[0].peakForceCoefficientOfVariationPercent = 999.0;

        const auto csvPath = QDir(root).filePath(QStringLiteral("metric-interpretation.csv"));
        const auto impossiblePath = QDir(root).filePath(QStringLiteral("missing-parent/results.csv"));
        assert(!training.exportResultsToCSV(impossiblePath));
        {
            QFile old(csvPath);
            assert(old.open(QIODevice::WriteOnly | QIODevice::Truncate));
            assert(old.write("previous export") == 15);
        }
        const auto recorded = stats.repetitions;
        stats.repetitions.clear();
        assert(!training.exportResultsToCSV(csvPath));
        {
            QFile old(csvPath);
            assert(old.open(QIODevice::ReadOnly));
            assert(old.readAll() == QByteArray("previous export"));
        }
        stats.repetitions = recorded;
        assert(training.exportResultsToCSV(csvPath));
        QFile csv(csvPath);
        assert(csv.open(QIODevice::ReadOnly | QIODevice::Text));
        QTextStream in(&csv);
        in.setCodec("UTF-8");
        const auto header = in.readLine().split(',');
        const auto row1 = in.readLine().split(',');
        const auto row2 = in.readLine().split(',');
        assert(header.size() == 17 && row1.size() == 17 && row2.size() == 17);
        assert(header[14] == QStringLiteral("Interpretacja_celu"));
        assert(header[15] == QStringLiteral("Wykluczone_serii"));
        assert(header[16] == QStringLiteral("Rekord_prawidłowy"));
        for (const auto& row : {row1, row2}) {
            assert(row[9].toDouble() == 60.0);
            assert(row[10].toDouble() == 60.0);
            assert(row[11].toDouble() == 100.0);
            assert(row[12].toDouble() == 0.0);
        }
        assert(row1[8] == QStringLiteral("tak"));
        assert(row2[8] == QStringLiteral("n/d"));
        assert(row1[14] == QStringLiteral("peak_at_or_above_target"));
        assert(row2[14] == row1[14]);
        assert(row1[15] == QStringLiteral("1") && row2[15] == row1[15]);
        assert(row1[16] == QStringLiteral("tak") && row2[16] == QStringLiteral("nie"));

        // Deliberately corrupt cached exercise totals: the shared record must
        // use the same validated raw subset as CSV, with milliseconds explicit.
        stats.avgPeakForce = stats.maxPeakForce = 1000000.0;
        stats.completedReps = 2;
        stats.avgReactionTime = 5000.0;
        training.m_activeSessionId = QStringLiteral("synthetic-session");
        const auto exported = training.buildSharedTrainingRecord(QStringLiteral("synthetic-patient"));
        const auto result = exported.value("exercise_results").toArray().first().toObject();
        assert(result.value("completed_repetitions").toInt() == 1);
        assert(result.value("recorded_repetitions").toInt() == 2);
        assert(result.value("excluded_repetitions").toInt() == 1);
        assert(result.value("average_peak_force_n").toDouble() == 60.0);
        assert(result.value("maximum_peak_force_n").toDouble() == 60.0);
        assert(result.value("average_reaction_time_ms").toDouble() == 50.0);
        assert(result.value("average_time_to_peak_ms").toDouble() == 50.0);
        const auto exportedSeries = result.value("series").toArray();
        assert(exportedSeries.size() == 1);
        const auto summary = exportedSeries.first().toObject();
        assert(summary.value("repetition_count").toInt() == 1);
        assert(summary.value("excluded_repetition_count").toInt() == 1);
        assert(summary.value("average_peak_force_n").toDouble() == 60.0);
        assert(summary.value("maximum_peak_force_n").toDouble() == 60.0);
        assert(summary.value("target_achievement_percent").toDouble() == 100.0);
        assert(summary.value("peak_force_cv_percent").toDouble() == 0.0);
        const auto repetitions = result.value("repetitions").toArray();
        assert(repetitions.size() == 2);
        assert(repetitions[0].toObject().value("record_valid").toBool());
        assert(!repetitions[1].toObject().value("record_valid").toBool(true));
        return 0;
    }

    static int validatePlanLimits(const QString& root)
    {
        tab::TrainingTab training;
        const auto initial = plan();
        training.addExercise(initial[0]);
        assert(training.getExercisePlan().size() == 1);
        auto invalid = initial[0];
        invalid.seriesCount = 21;
        training.addExercise(invalid);
        assert(training.getExercisePlan().size() == 1);
        invalid = initial[0]; invalid.repsPerSeries = 51;
        training.addExercise(invalid);
        assert(training.getExercisePlan().size() == 1);
        invalid = initial[0]; invalid.targetForce = 501.0;
        training.addExercise(invalid);
        assert(training.getExercisePlan().size() == 1);
        invalid = initial[0]; invalid.restTime = 301.0;
        training.addExercise(invalid);
        assert(training.getExercisePlan().size() == 1);
        invalid = initial[0]; invalid.restTime = 1.5;
        training.addExercise(invalid);
        assert(training.getExercisePlan().size() == 1);

        const QString csv = QDir(root).filePath(QStringLiteral("plan-limits.csv"));
        const auto writeCsv = [&csv](const QString& rows,
                                     const QString& header = QStringLiteral("name,series,reps,force,rest,game")) {
            QFile file(csv);
            assert(file.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate));
            QTextStream out(&file);
            out.setCodec("UTF-8");
            out << header << '\n' << rows;
        };
        // Both numbers would be valid under the old positional-only importer.
        for (const auto& reversedHeader : {
                 QStringLiteral("Nazwa,Powtórzenia,Serie,Siła_celu,Odpoczynek,Typ_gry"),
                 QStringLiteral("name,reps,series,force,rest")}) {
            const bool hasGame = reversedHeader.endsWith(QStringLiteral("Typ_gry"));
            writeCsv(hasGame ? QStringLiteral("swapped,8,3,50,60,none\n")
                             : QStringLiteral("swapped,8,3,50,60\n"), reversedHeader);
            assert(!training.importTrainingPlan(csv));
            assert(training.getExercisePlan().size() == 1);
            const auto unchanged = training.getExercisePlan()[0];
            assert(unchanged.name == initial[0].name);
            assert(unchanged.seriesCount == initial[0].seriesCount);
            assert(unchanged.repsPerSeries == initial[0].repsPerSeries);
        }
        writeCsv(QStringLiteral("legacy,2,7,50,60\n"),
                 QStringLiteral("legacy header without known labels"));
        assert(training.importTrainingPlan(csv));
        assert(training.getExercisePlan().size() == 1);
        assert(training.getExercisePlan()[0].seriesCount == 2);
        assert(training.getExercisePlan()[0].repsPerSeries == 7);
        training.clearPlan();
        training.addExercise(initial[0]);
        writeCsv(QStringLiteral("valid,3,8,50,60,none\ninvalid,3,8,no-number,60,none\n"));
        assert(!training.importTrainingPlan(csv));
        assert(training.getExercisePlan().size() == 1);
        assert(training.getExercisePlan()[0].name == initial[0].name);
        writeCsv(QStringLiteral("invalid,21,8,50,60,none\n"));
        assert(!training.importTrainingPlan(csv));
        assert(training.getExercisePlan()[0].name == initial[0].name);
        writeCsv(QStringLiteral("boundary,20,50,500,300,none\n"));
        assert(training.importTrainingPlan(csv));
        assert(training.getExercisePlan().size() == 1);
        assert(training.getExercisePlan()[0].seriesCount == 20);
        assert(training.getExercisePlan()[0].repsPerSeries == 50);
        assert(training.getExercisePlan()[0].targetForce == 500.0);
        assert(training.getExercisePlan()[0].restTime == 300.0);
        const auto exportedPath = QDir(root).filePath(QStringLiteral("exported-plan.csv"));
        assert(!training.exportTrainingPlan(QDir(root).filePath(QStringLiteral("missing-parent/plan.csv"))));
        {
            QFile old(exportedPath);
            assert(old.open(QIODevice::WriteOnly | QIODevice::Truncate));
            assert(old.write("previous export") == 15);
        }
        assert(training.exportTrainingPlan(exportedPath));
        QFile exported(exportedPath);
        assert(exported.open(QIODevice::ReadOnly));
        const auto savedBytes = exported.readAll();
        assert(savedBytes.contains("boundary,20,50,500,300,none"));
        assert(!savedBytes.contains("previous export"));
        exported.close();
        assert(training.importTrainingPlan(exportedPath));
        using biofeedback::training::SessionState;
        assert(training.m_stateMachine.restore(SessionState::Paused, SessionState::Active));
        assert(!training.exportTrainingPlan(exportedPath));
        assert(!training.exportResultsToCSV(exportedPath));
        assert(exported.open(QIODevice::ReadOnly));
        assert(exported.readAll() == savedBytes);
        exported.close();

        assert(training.m_stateMachine.restore(SessionState::Idle));
        training.clearPlan();
        auto quoted = initial[0];
        quoted.name = QStringLiteral("Ścisk, \"lewa ręka\"");
        training.addExercise(quoted);
        assert(training.exportTrainingPlan(exportedPath));
        assert(exported.open(QIODevice::ReadOnly));
        const auto quotedBytes = exported.readAll();
        assert(quotedBytes.contains("\"Ścisk, \"\"lewa ręka\"\"\""));
        exported.close();
        assert(training.importTrainingPlan(exportedPath));
        assert(training.getExercisePlan().size() == 1);
        assert(training.getExercisePlan()[0].name == quoted.name);

        for (const auto& malformed : {
                 QStringLiteral("\"unclosed,3,8,50,60,none\n"),
                 QStringLiteral("\"name\"tail,3,8,50,60,none\n"),
                 QStringLiteral("bad\"quote,3,8,50,60,none\n")}) {
            writeCsv(malformed);
            assert(!training.importTrainingPlan(csv));
            assert(training.getExercisePlan().size() == 1);
            assert(training.getExercisePlan()[0].name == quoted.name);
        }
        auto multiline = quoted;
        multiline.name = QStringLiteral("line one\nline two");
        training.addExercise(multiline);
        assert(!training.exportTrainingPlan(exportedPath));
        assert(exported.open(QIODevice::ReadOnly));
        assert(exported.readAll() == quotedBytes);
        exported.close();

        // An empty plan cannot be read back; do not overwrite a valid plan
        // or create a header-only file when the editor has no exercises.
        training.clearPlan();
        assert(!training.exportTrainingPlan(exportedPath));
        assert(exported.open(QIODevice::ReadOnly));
        assert(exported.readAll() == quotedBytes);
        exported.close();
        const auto emptyPath = QDir(root).filePath(QStringLiteral("empty-plan-not-exported.csv"));
        assert(!training.exportTrainingPlan(emptyPath));
        assert(!QFile::exists(emptyPath));
        return 0;
    }

    static int validateSensorResume(const QString& root)
    {
        tab::TrainingTab training;
        training.addExercise(plan()[0]);
        training.m_analyticsWidget->setHistoryFilePath(
            QDir(root).filePath(QStringLiteral("sensor-resume-history.json")));
        assert(training.m_analyticsWidget->beginSession());
        using biofeedback::training::SessionState;
        assert(training.m_stateMachine.restore(SessionState::Paused, SessionState::Active));
        training.m_sessionClock.start();
        int resumed = 0, stopped = 0;
        QObject::connect(&training, &TrainingTab::trainingResumed, &training, [&] { ++resumed; });
        QObject::connect(&training, &TrainingTab::trainingStopped, &training, [&] { ++stopped; });
        auto engine = std::make_shared<biofeedback::measurement::MeasurementEngine>();
        training.setMeasurementEngine(engine);
        training.setSensorCalibrationReady(true);

        // Modal warning is closed by the existing offscreen dialog helper.
        answerRecoveryPrompt();
        training.resumeTraining();
        assert(training.isTrainingPaused() && resumed == 0);

#ifdef Q_OS_LINUX
        // Use the real serial implementation and a synthetic PTY, never hardware.
        const int master = ::posix_openpt(O_RDWR | O_NOCTTY);
        assert(master >= 0 && ::grantpt(master) == 0 && ::unlockpt(master) == 0);
        char slaveName[256]{};
        assert(::ptsname_r(master, slaveName, sizeof(slaveName)) == 0);
        auto serial = std::make_shared<sensor::SerialCommunication>();
        assert(serial->connect(slaveName, 115200));
        training.setSerialConnection(serial);

        // Connected and calibrated, but no committed sample.
        answerRecoveryPrompt();
        training.resumeTraining();
        assert(training.isTrainingPaused() && resumed == 0);

        biofeedback::measurement::MeasurementInput input;
        input.hasTimestamp = true;
        input.deviceTimestampMs = 100;
        input.sensorValid = true;
        input.source = "synthetic-pty";
        input.unit = "N";
        input.value = 25.0;
        assert(engine->ingest(input).isValid());
        QThread::msleep(350);
        answerRecoveryPrompt();
        training.resumeTraining();
        assert(training.isTrainingPaused() && resumed == 0);

        // A newly committed rejected sample is not a valid resume permit.
        input.deviceTimestampMs += 100;
        input.sensorValid = false;
        assert(!engine->ingest(input).isValid());
        answerRecoveryPrompt();
        training.resumeTraining();
        assert(training.isTrainingPaused() && resumed == 0);

        input.deviceTimestampMs += 100;
        input.sensorValid = true;
        assert(engine->ingest(input).isValid());
        training.resumeTraining();
        assert(training.isTrainingActive() && resumed == 1);
        training.m_timer->start();
#endif

        // Loss of calibration interrupts both active and paused sessions.
        training.setSensorCalibrationReady(false);
        assert(training.m_stateMachine.state() == SessionState::Interrupted);
        assert(stopped == 1 && !training.m_timer->isActive() && !training.m_restTimer->isActive());
        training.setSensorCalibrationReady(false);
        assert(stopped == 1);
#ifdef Q_OS_LINUX
        serial->disconnect();
        ::close(master);
#endif
        return 0;
    }

    static int validateForceFreshness(const QString& root)
    {
        tab::TrainingTab training;
        training.addExercise(plan()[0]);
        training.m_analyticsWidget->setHistoryFilePath(
            QDir(root).filePath(QStringLiteral("force-freshness-history.json")));
        assert(training.m_analyticsWidget->beginSession());
        using biofeedback::training::SessionState;
        assert(training.m_stateMachine.restore(SessionState::Active));
        training.m_sessionClock.start();
        training.m_currentExerciseIndex = 0;
        training.setSensorCalibrationReady(true);
        biofeedback::measurement::MeasurementEngine engine;
        biofeedback::measurement::MeasurementInput input;
        input.hasTimestamp = true;
        input.deviceTimestampMs = 100;
        input.sensorValid = true;
        input.source = "synthetic-freshness";
        input.unit = "N";
        input.value = 25.0;
        training.onMeasurementSample(engine.ingest(input));
        training.refreshLiveUi();
        assert(training.m_lblCurrentForce->text() == QStringLiteral("25.00 N"));
        assert(training.m_forceBar->value() == 50);
        // BF-080/081: unequal time steps are represented at unequal x steps;
        // the signed force is retained as a live diagnostic, not used as magnitude.
        TrainingProgressWidget trace;
        trace.setCurrentForce(10.0, 1000000000ULL);
        trace.setCurrentForce(20.0, 1100000000ULL);
        trace.setCurrentForce(30.0, 1400000000ULL);
        assert(trace.m_forceHistory.size() == 3);
        const auto x0 = trace.traceTimeFraction(1000000000ULL, 1400000000ULL);
        const auto x1 = trace.traceTimeFraction(1100000000ULL, 1400000000ULL);
        assert(std::abs((1.0 - x1) / (x1 - x0) - 3.0) < 1e-8);
        trace.setCurrentForce(40.0, 1400000000ULL);
        assert(trace.m_forceHistory.size() == 3 && trace.m_forceHistory.back().force == 40.0);
        trace.setCurrentForce(99.0, 1300000000ULL);
        assert(trace.m_forceHistory.back().force == 40.0);
        trace.setCurrentForce(5.0, 10000000000ULL);
        assert(trace.m_forceHistory.size() == 1);
        input.deviceTimestampMs += 100;
        input.value = -25.0;
        training.onMeasurementSample(engine.ingest(input));
        training.refreshLiveUi();
        assert(training.m_lblCurrentForce->text() == QStringLiteral("25.00 N"));
        assert(training.m_lblCurrentForce->toolTip().contains(QStringLiteral("-25.00 N")));
        assert(training.buildExecutionCheckpoint().value("force_quantity").toString() ==
               QStringLiteral("force_magnitude_n"));

        // BF-074: a saturated bar must distinguish above-target force from
        // exact target attainment. A training target is not a safety limit.
        input.deviceTimestampMs += 100;
        input.value = 50.0;
        training.onMeasurementSample(engine.ingest(input));
        training.refreshLiveUi();
        assert(training.m_forceBar->value() == 100);
        assert(!training.m_forceBar->format().contains(QStringLiteral("Powyżej celu")));
        input.deviceTimestampMs += 100;
        input.value = 60.0;
        training.onMeasurementSample(engine.ingest(input));
        training.refreshLiveUi();
        assert(training.m_lblCurrentForce->text() == QStringLiteral("60.00 N"));
        assert(training.m_forceBar->format().contains(QStringLiteral("Powyżej celu")));
        input.deviceTimestampMs += 100;
        input.value = 25.0;
        training.onMeasurementSample(engine.ingest(input));
        training.refreshLiveUi();
        assert(!training.m_forceBar->format().contains(QStringLiteral("Powyżej celu")));
        assert(training.m_forceBar->value() == 50);

        input.deviceTimestampMs += 100;
        input.sensorValid = false;
        training.onMeasurementSample(engine.ingest(input));
        training.refreshLiveUi();
        // Missing data must never be shown as a measured force of zero.
        assert(training.m_lblCurrentForce->text() == QStringLiteral("—"));
        assert(training.m_forceBar->value() <= 0);
        assert(training.isTrainingPaused());

        input.deviceTimestampMs += 100;
        input.sensorValid = true;
        training.onMeasurementSample(engine.ingest(input));
        training.refreshLiveUi();
        assert(training.isTrainingPaused());
        assert(training.m_lblCurrentForce->text() == QStringLiteral("—"));
        // Test the next expiry interval independently; the public resume gate
        // (connected, calibrated and fresh sample) is covered in validateSensorResume.
        assert(training.m_stateMachine.resume());
        training.armInitialForceDeadline();
        input.deviceTimestampMs += 100;
        training.onMeasurementSample(engine.ingest(input));
        training.refreshLiveUi();
        assert(training.m_lblCurrentForce->text() == QStringLiteral("25.00 N"));
        QThread::msleep(350);
        training.onTimerTick();
        assert(training.isTrainingPaused());
        assert(training.m_lblCurrentForce->text() == QStringLiteral("—"));
        assert(training.m_forceBar->value() <= 0);
        training.stopTraining(false);
        return 0;
    }

    static int seedActive(const QString& root)
    {
        tab::TrainingTab training;
        const auto exercises = plan();
        for (const auto& exercise : exercises) training.addExercise(exercise);
        const QString history = QDir(root).filePath(QStringLiteral("training_history.json"));
        training.m_analyticsWidget->setHistoryFilePath(history);
        assert(training.m_analyticsWidget->beginSession());
        training.m_analyticsWidget->setStats(emptyStats(), 12, 9);

        assert(training.m_stateMachine.restore(
            biofeedback::training::SessionState::Paused,
            biofeedback::training::SessionState::Active));
        training.m_currentExerciseIndex = 1;
        training.m_currentSeriesIndex = 0;
        training.m_currentRepIndex = 1;
        training.m_trainingClock.restore(12000, 9000);
        training.m_sessionClock.start();
        training.m_repetitionDetector.setTargetForce(50.0);
        biofeedback::training::RepetitionRecord completed;
        assert(!training.m_repetitionDetector.process(900, 0.0, true, completed));
        assert(!training.m_repetitionDetector.process(1000, 15.0, true, completed));
        assert(!training.m_repetitionDetector.process(1100, 30.0, true, completed));
        assert(training.m_repetitionDetector.isActive());

        training.m_analyticsWidget->setExecutionState(training.buildExecutionCheckpoint());
        assert(training.m_analyticsWidget->saveSessionCheckpoint());
        // Deliberately bypass destructors: this child models abrupt process death.
        std::_Exit(0);
    }

    static bool load(tab::TrainingTab& training, const QString& root)
    {
        answerRecoveryPrompt();
        training.setCurrentPatientContext(QString(), root);
        return training.m_stateMachine.running();
    }

    static int verifyActive(const QString& root)
    {
        tab::TrainingTab training;
        assert(load(training, root));
        assert(training.isTrainingPaused());
        // A valid recovered session must not accept a checkpoint with a plan
        // outside the same limits used by the editor and CSV importer.
        const QJsonObject baseline = training.buildExecutionCheckpoint();
        const auto rejectPlanValue = [&training, &baseline](const QString& field, double value) {
            QJsonObject malformed = baseline;
            QJsonArray exercises = malformed.value("exercise_plan").toArray();
            QJsonObject exercise = exercises.at(1).toObject();
            exercise.insert(field, value);
            exercises.replace(1, exercise);
            malformed.insert("exercise_plan", exercises);
            assert(!training.restoreExecutionCheckpoint(malformed));
            assert(training.m_exercisePlan[1].seriesCount == 3);
            assert(training.m_exercisePlan[1].targetForce == 50.0);
            assert(training.isTrainingPaused());
        };
        rejectPlanValue(QStringLiteral("series_count"), 21);
        rejectPlanValue(QStringLiteral("repetitions_per_series"), 51);
        rejectPlanValue(QStringLiteral("target_force_n"), 501.0);
        rejectPlanValue(QStringLiteral("rest_seconds"), 301.0);
        rejectPlanValue(QStringLiteral("rest_seconds"), 1.5);
        QJsonObject invalidRest = baseline;
        invalidRest.insert("rest_remaining_ms", 300001.0);
        assert(!training.restoreExecutionCheckpoint(invalidRest));
        assert(training.m_exercisePlan.size() == 2);
        assert(training.m_exercisePlan[1].name == QStringLiteral("Grip B"));
        assert(training.m_currentExerciseIndex == 1);
        assert(training.m_currentSeriesIndex == 0);
        assert(training.m_currentRepIndex == 1);
        assert(training.m_trainingClock.sessionMilliseconds() == 12000);
        assert(training.m_trainingClock.activeMilliseconds() == 9000);

        const auto detector = training.m_repetitionDetector.snapshot();
        assert(detector.active);
        assert(detector.sampleCount == 2);
        assert(detector.samples.size() == 2);
        assert(detector.samples[0].timestampMs == 1000);
        assert(detector.samples[1].timestampMs == 1100);

        assert(training.m_stateMachine.resume());
        biofeedback::training::RepetitionRecord completed;
        assert(!training.m_repetitionDetector.process(1200, 45.0, true, completed));
        assert(!training.m_repetitionDetector.process(1300, 60.0, true, completed));
        assert(training.m_repetitionDetector.process(1400, 0.0, true, completed));
        training.onRepetitionDetected(completed);
        assert(training.m_exerciseStats[1].completedReps == 1);
        assert(training.m_exerciseStats[1].repetitions.size() == 1);
        assert(training.m_exerciseStats[1].repetitions[0].repetitionIndex == 2);
        assert(training.m_currentRepIndex == 2);

        // Persist a paused rest with a non-round millisecond remainder.
        assert(training.m_stateMachine.restore(
            biofeedback::training::SessionState::Paused,
            biofeedback::training::SessionState::Resting,
            biofeedback::training::RestTarget::NextSeries));
        training.m_restDurationMs = 12345;
        training.m_restClock.invalidate();
        assert(training.saveExecutionCheckpoint());
        std::_Exit(0);
    }

    static int verifyRest(const QString& root)
    {
        tab::TrainingTab training;
        assert(load(training, root));
        assert(training.isTrainingPaused());
        assert(training.m_stateMachine.resting());
        assert(training.m_stateMachine.restTarget() ==
               biofeedback::training::RestTarget::NextSeries);
        assert(training.m_restDurationMs == 12345);
        assert(training.m_restTimeRemaining == 13);
        assert(training.m_currentExerciseIndex == 1);
        assert(training.m_currentSeriesIndex == 0);
        assert(training.m_currentRepIndex == 2);
        assert(training.m_exerciseStats[1].completedReps == 1);
        assert(training.m_exerciseStats[1].repetitions.size() == 1);
        assert(training.m_exerciseStats[1].repetitions[0].repetitionIndex == 2);
        assert(training.saveExecutionCheckpoint());
        std::_Exit(0);
    }
};
} // namespace tab

int main(int argc, char** argv)
{
    if (argc > 1)
        return tab::TrainingTabProcessRestartRegression::child(argc, argv);

    QApplication app(argc, argv);
    QTemporaryDir temporary;
    assert(temporary.isValid());
    const QString root = temporary.path();
    const QString executable = QCoreApplication::applicationFilePath();

    const QStringList stages = {
        QStringLiteral("--validate-queue-quality"),
        QStringLiteral("--validate-queue-loss"),
        QStringLiteral("--validate-csv-metric"),
        QStringLiteral("--validate-plan-limits"),
        QStringLiteral("--validate-menu-ownership"),
        QStringLiteral("--validate-progress-repaint"),
        QStringLiteral("--validate-force-freshness"),
        QStringLiteral("--validate-game-signal-loss"),
        QStringLiteral("--validate-sensor-resume"),
        QStringLiteral("--seed-active"),
        QStringLiteral("--verify-active"),
        QStringLiteral("--verify-rest"),
        QStringLiteral("--verify-rest-again")
    };
    for (const QString& stage : stages) {
        QProcess process;
        process.start(executable, {stage, root});
        assert(process.waitForStarted(10000));
        assert(process.waitForFinished(30000));
        if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
            qCritical().noquote() << "Restart stage failed:" << stage
                                  << "exit" << process.exitCode()
                                  << "stderr:" << process.readAllStandardError()
                                  << "stdout:" << process.readAllStandardOutput();
            return 1;
        }
    }
    return 0;
}
