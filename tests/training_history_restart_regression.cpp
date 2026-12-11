#include "tab/TrainingAnalyticsWidget.hpp"

#include <QApplication>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QTemporaryDir>
#include <QTableWidget>
#include <QPointer>
#include <QtCharts/QChartView>
#include <QtCharts/QChart>
#include <QtCharts/QXYSeries>
#include <QtCharts/QValueAxis>
#include <limits>

#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cmath>

using namespace tab;

static ExerciseStats makeStats(int repetitions)
{
    ExerciseStats stats;
    stats.exerciseName = QStringLiteral("Test grip");
    stats.completedReps = repetitions;
    stats.completedSeries = 1;
    stats.avgPeakForce = 42.5;
    stats.maxPeakForce = 48.0;
    stats.avgReactionTime = 0.32;
    stats.consistencyScore = 91.0;

    biofeedback::training::SeriesSummary series;
    series.repetitionCount = static_cast<std::size_t>(repetitions);
    series.excludedRepetitionCount = static_cast<std::size_t>(repetitions + 1);
    series.averagePeakForceN = 42.5;
    series.maximumPeakForceN = 48.0;
    series.averageDurationMs = 720.0;
    series.averageTimeToPeakMs = 320.0;
    series.targetAchievementPercent = 80.0;
    series.peakForceCoefficientOfVariationPercent = 9.0;
    stats.series.append(series);

    for (int index = 0; index < repetitions; ++index) {
        TrainingRepetitionRecord record;
        record.seriesIndex = 1;
        record.repetitionIndex = index + 1;
        record.measurement.startTimestampMs = 1000U + static_cast<std::uint32_t>(index * 1000);
        record.measurement.endTimestampMs = 1720U + static_cast<std::uint32_t>(index * 1000);
        record.measurement.durationMs = 720;
        record.measurement.timeToPeakMs = 320;
        record.measurement.peakForceN = 42.5 + index;
        record.measurement.meanForceN = 30.0;
        record.measurement.sampleCount = 2;
        record.measurement.samples.push_back({record.measurement.startTimestampMs, 10.0});
        record.measurement.samples.push_back({record.measurement.endTimestampMs, 5.0});
        stats.repetitions.append(record);
    }
    return stats;
}

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    QTemporaryDir temporary;
    assert(temporary.isValid());
    const QString historyPath = temporary.filePath(QStringLiteral("training_history.json"));

    QJsonObject checkpoint;
    checkpoint.insert("format_version", 2);
    checkpoint.insert("current_exercise_index", 0);
    checkpoint.insert("current_series_index", 0);
    checkpoint.insert("current_repetition_index", 1);
    checkpoint.insert("session_elapsed_ms", 12500.0);
    checkpoint.insert("active_elapsed_ms", 9000.0);

    {
        TrainingAnalyticsWidget firstProcess;
        firstProcess.setHistoryFilePath(historyPath);
        assert(firstProcess.beginSession());
        firstProcess.setStats({makeStats(1)}, 12, 9);
        firstProcess.setExecutionState(checkpoint);
        assert(firstProcess.saveSessionCheckpoint());
    }

    // A new widget instance models a fresh application process loading the
    // durable history file after an unexpected shutdown.
    {
        TrainingAnalyticsWidget restartedProcess;
        restartedProcess.setHistoryFilePath(historyPath);
        QJsonObject recoveredEntry;
        assert(restartedProcess.recoverPendingSession(recoveredEntry));

        const auto restored = restartedProcess.currentStats();
        assert(restored.size() == 1);
        assert(restored[0].exerciseName == QStringLiteral("Test grip"));
        assert(restored[0].completedReps == 1);
        assert(restored[0].series.size() == 1);
        assert(restored[0].series[0].excludedRepetitionCount == 2); // BF-096 round trip
        // BF-095/096: the series UI must expose both exclusions and the actual
        // lower-bound peak metric, not imply a clinically safe target zone.
        bool interpretationVisible = false;
        for (auto* table : restartedProcess.findChildren<QTableWidget*>()) {
            int peakColumn = -1, excludedColumn = -1;
            for (int col = 0; col < table->columnCount(); ++col) {
                const auto* header = table->horizontalHeaderItem(col);
                if (!header) continue;
                if (header->text() == QStringLiteral("Szczyt ≥ próg [%]")) peakColumn = col;
                if (header->text() == QStringLiteral("Wykluczone")) excludedColumn = col;
            }
            if (peakColumn >= 0 && excludedColumn >= 0 && table->rowCount() == 1) {
                const auto* peak = table->item(0, peakColumn);
                const auto* excluded = table->item(0, excludedColumn);
                interpretationVisible = peak && excluded && peak->text() == QStringLiteral("80.0") &&
                    excluded->text() == QStringLiteral("2");
            }
        }
        assert(interpretationVisible);
        assert(restored[0].repetitions.size() == 1);
        assert(restored[0].repetitions[0].measurement.samples.size() == 2);
        assert(restored[0].repetitions[0].measurement.samples[1].timestampMs == 1720U);
        assert(std::abs(restored[0].repetitions[0].measurement.peakForceN - 42.5) < 0.001);
        assert(recoveredEntry.value("execution_state").toObject()
                   .value("current_repetition_index").toInt() == 1);

        // Updating the recovered session must replace its checkpoint row,
        // not append a duplicate session.
        checkpoint.insert("current_repetition_index", 2);
        restartedProcess.setStats({makeStats(2)}, 18, 14);
        restartedProcess.setExecutionState(checkpoint);
        assert(restartedProcess.saveSessionCheckpoint());

        QFile file(historyPath);
        assert(file.open(QIODevice::ReadOnly));
        const QJsonDocument document = QJsonDocument::fromJson(file.readAll());
        assert(document.isArray());
        assert(document.array().size() == 1);
        const QJsonObject updatedEntry = document.array().first().toObject();
        assert(updatedEntry.value("session_status").toString() == "in_progress");
        assert(updatedEntry.value("repetition_count").toInt() == 2);
        const auto persistedSeries = updatedEntry.value("exercises").toArray().first().toObject()
            .value("series").toArray().first().toObject();
        assert(persistedSeries.value("target_metric").toString() ==
               QStringLiteral("peak_at_or_above_target"));
        assert(persistedSeries.value("target_achievement_percent").toDouble() == 80.0);
        assert(updatedEntry.value("exercises").toArray().first().toObject()
                   .value("series").toArray().first().toObject()
                   .value("excluded_repetition_count").toInt(-1) == 3);
        assert(updatedEntry.value("execution_state").toObject()
                   .value("current_repetition_index").toInt() == 2);
        assert(updatedEntry.value("exercises").toArray().first().toObject()
                   .value("repetitions").toArray().size() == 2);
    }

    // Deferred patient changes must not take effect after an interim checkpoint.
    // Historical row activation must not overwrite live session measurements.
    {
        const QString pathA = temporary.filePath(QStringLiteral("patient_a.json"));
        const QString pathB = temporary.filePath(QStringLiteral("patient_b.json"));
        auto bytes = [](const QString& path) {
            QFile file(path);
            assert(file.open(QIODevice::ReadOnly));
            return file.readAll();
        };
        {
            TrainingAnalyticsWidget other;
            other.setHistoryFilePath(pathB);
            assert(other.beginSession());
            auto previous = makeStats(3);
            previous.exerciseName = QStringLiteral("Other session");
            other.setStats({previous}, 36, 27);
            other.setSessionCompleted(true);
            assert(other.saveSessionAutomatically());
        }
        const QByteArray originalB = bytes(pathB);
        TrainingAnalyticsWidget current;
        current.setHistoryFilePath(pathA);
        assert(current.beginSession());
        current.setStats({makeStats(1)}, 12, 9);
        assert(current.saveSessionCheckpoint());
        current.setStats({makeStats(2)}, 24, 18);
        assert(QMetaObject::invokeMethod(&current, "onHistoryEntryActivated",
                                          Qt::DirectConnection, Q_ARG(int, 0), Q_ARG(int, 0)));
        assert(current.currentStats().first().completedReps == 2);
        QJsonObject forbiddenRecovery;
        assert(!current.recoverPendingSession(forbiddenRecovery));
        current.setHistoryFilePath(pathB);
        assert(current.saveSessionCheckpoint());
        assert(current.currentStats().first().completedReps == 2);
        assert(bytes(pathB) == originalB);
        const auto checkpointA = QJsonDocument::fromJson(bytes(pathA)).array();
        assert(checkpointA.size() == 1);
        assert(checkpointA.first().toObject().value("repetition_count").toInt() == 2);
        assert(checkpointA.first().toObject().value("session_status").toString() == "in_progress");
        current.setStats({makeStats(4)}, 48, 36);
        current.setSessionCompleted(true);
        assert(current.saveSessionAutomatically());
        assert(current.currentStats().isEmpty());
        assert(bytes(pathB) == originalB);
        const QByteArray finalizedA = bytes(pathA);
        const auto historyA = QJsonDocument::fromJson(finalizedA).array();
        assert(historyA.size() == 1);
        assert(historyA.first().toObject().value("repetition_count").toInt() == 4);
        assert(historyA.first().toObject().value("session_status").toString() == "completed");
        assert(current.beginSession());
        current.setStats({makeStats(1)}, 12, 9);
        assert(current.saveSessionAutomatically());
        assert(bytes(pathA) == finalizedA);
        const auto historyB = QJsonDocument::fromJson(bytes(pathB)).array();
        assert(historyB.size() == 2);
        assert(historyB.first().toObject().value("repetition_count").toInt() == 3);
    }

    // BF-RPI-C23: invalid history selection is a no-op in the idle viewer.
    {
        const auto path = temporary.filePath(QStringLiteral("history-selection.json"));
        {
            TrainingAnalyticsWidget writer;
            writer.setHistoryFilePath(path);
            assert(writer.beginSession());
            writer.setStats({makeStats(3)}, 36, 27);
            writer.setSessionCompleted(true);
            assert(writer.saveSessionAutomatically());
        }
        const auto readHistory = [&]() {
            QFile file(path);
            assert(file.open(QIODevice::ReadOnly));
            return file.readAll();
        };
        const auto before = readHistory();
        TrainingAnalyticsWidget viewer;
        viewer.setHistoryFilePath(path);
        viewer.setStats({makeStats(1)}, 12, 9);
        for (int row : {-1, 1, std::numeric_limits<int>::max()}) {
            assert(QMetaObject::invokeMethod(&viewer, "onHistoryEntryActivated",
                Qt::DirectConnection, Q_ARG(int, row), Q_ARG(int, 0)));
            assert(viewer.currentStats().size() == 1);
            assert(viewer.currentStats().first().completedReps == 1);
            assert(readHistory() == before);
        }
        assert(QMetaObject::invokeMethod(&viewer, "onHistoryEntryActivated",
            Qt::DirectConnection, Q_ARG(int, 0), Q_ARG(int, 0)));
        assert(viewer.currentStats().size() == 1);
        assert(viewer.currentStats().first().completedReps == 3);
        assert(readHistory() == before);
    }

    // Well-formed JSON can still contain invalid numeric representations.
    // The entire pending session must be rejected transactionally, with its
    // original bytes intact and no replacement checkpoint permitted.
    {
        QFile source(historyPath);
        assert(source.open(QIODevice::ReadOnly));
        const auto original = QJsonDocument::fromJson(source.readAll()).array();
        assert(original.size() == 1);
        const QJsonValue badValues[] = {QJsonValue(-1.0), QJsonValue(0.5),
            QJsonValue(4294967296.0), QJsonValue(QStringLiteral("1000")),
            QJsonValue(QJsonValue::Null), QJsonValue(QJsonValue::Undefined)};
        int caseNumber = 0;
        for (const auto& bad : badValues) {
            auto entry = original.first().toObject();
            auto exercises = entry.value("exercises").toArray();
            auto exercise = exercises.first().toObject();
            auto reps = exercise.value("repetitions").toArray();
            auto rep = reps.first().toObject();
            if (bad.isUndefined()) rep.remove("start_timestamp_ms");
            else rep.insert("start_timestamp_ms", bad);
            reps.replace(0, rep);
            exercise.insert("repetitions", reps);
            exercises.replace(0, exercise);
            entry.insert("exercises", exercises);
            const auto payload = QJsonDocument(QJsonArray{entry}).toJson();
            const QString path = temporary.filePath(QStringLiteral("bad_numeric_%1.json").arg(caseNumber++));
            QFile file(path);
            assert(file.open(QIODevice::WriteOnly));
            assert(file.write(payload) == payload.size());
            file.close();
            TrainingAnalyticsWidget analytics;
            analytics.setHistoryFilePath(path);
            QJsonObject recovered;
            assert(!analytics.recoverPendingSession(recovered));
            assert(recovered.isEmpty() && analytics.currentStats().isEmpty());
            assert(!analytics.beginSession());
            assert(!analytics.saveSessionCheckpoint());
            assert(file.open(QIODevice::ReadOnly));
            assert(file.readAll() == payload);
        }
    }

    // BF-096: malformed cached summary metrics cannot silently become zero.
    // The original checkpoint must remain intact, just as for malformed raw measurements.
    {
        QFile source(historyPath);
        assert(source.open(QIODevice::ReadOnly));
        const auto original = QJsonDocument::fromJson(source.readAll()).array();
        assert(original.size() == 1);
        const QJsonValue invalidMetrics[] = {QJsonValue(QStringLiteral("42.5")),
            QJsonValue(QJsonValue::Null), QJsonValue(QJsonValue::Undefined)};
        const QStringList exerciseKeys = {QStringLiteral("average_peak_force_n"),
            QStringLiteral("maximum_peak_force_n"), QStringLiteral("average_time_to_peak_seconds"),
            QStringLiteral("consistency_score_percent")};
        const QStringList seriesKeys = {QStringLiteral("average_peak_force_n"),
            QStringLiteral("maximum_peak_force_n"), QStringLiteral("average_duration_ms"),
            QStringLiteral("average_time_to_peak_ms"), QStringLiteral("target_achievement_percent"),
            QStringLiteral("peak_force_cv_percent")};
        int caseNumber = 0;
        for (bool seriesMetric : {false, true}) {
            const auto& keys = seriesMetric ? seriesKeys : exerciseKeys;
            for (const auto& key : keys) {
                for (const auto& bad : invalidMetrics) {
                    auto entry = original.first().toObject();
                    auto exercises = entry.value("exercises").toArray();
                    auto exercise = exercises.first().toObject();
                    if (seriesMetric) {
                        auto series = exercise.value("series").toArray();
                        auto summary = series.first().toObject();
                        if (bad.isUndefined()) summary.remove(key);
                        else summary.insert(key, bad);
                        series.replace(0, summary);
                        exercise.insert("series", series);
                    } else {
                        if (bad.isUndefined()) exercise.remove(key);
                        else exercise.insert(key, bad);
                    }
                    exercises.replace(0, exercise);
                    entry.insert("exercises", exercises);
                    const auto payload = QJsonDocument(QJsonArray{entry}).toJson();
                    const auto path = temporary.filePath(QStringLiteral("bad_summary_%1.json").arg(caseNumber++));
                    QFile file(path);
                    assert(file.open(QIODevice::WriteOnly));
                    assert(file.write(payload) == payload.size());
                    file.close();
                    TrainingAnalyticsWidget analytics;
                    analytics.setHistoryFilePath(path);
                    QJsonObject recovered;
                    assert(!analytics.recoverPendingSession(recovered));
                    assert(recovered.isEmpty() && analytics.currentStats().isEmpty());
                    assert(!analytics.beginSession());
                    assert(!analytics.saveSessionCheckpoint());
                    assert(file.open(QIODevice::ReadOnly));
                    assert(file.readAll() == payload);
                }
            }
        }
        assert(caseNumber == 30);
    }

    // BF-096: counters and one-based record indices must not silently default
    // to zero or accept negative, fractional or out-of-range values.
    {
        QFile source(historyPath);
        assert(source.open(QIODevice::ReadOnly));
        const auto original = QJsonDocument::fromJson(source.readAll()).array();
        assert(original.size() == 1);
        const QJsonValue badValues[] = {QJsonValue(-1), QJsonValue(1.5),
            QJsonValue(static_cast<double>(std::numeric_limits<int>::max()) + 1.0),
            QJsonValue(QStringLiteral("1")), QJsonValue(QJsonValue::Null),
            QJsonValue(QJsonValue::Undefined), QJsonValue(0)};
        const QStringList counterKeys = {QStringLiteral("completed_series"),
            QStringLiteral("completed_repetitions")};
        const QStringList indexKeys = {QStringLiteral("series_index"),
            QStringLiteral("repetition_index")};
        int caseNumber = 0;
        for (bool recordIndex : {false, true}) {
            const auto& keys = recordIndex ? indexKeys : counterKeys;
            for (const auto& key : keys) {
                for (const auto& bad : badValues) {
                    if (!recordIndex && bad.isDouble() && bad.toDouble() == 0.0) continue;
                    auto entry = original.first().toObject();
                    auto exercises = entry.value("exercises").toArray();
                    auto exercise = exercises.first().toObject();
                    if (recordIndex) {
                        auto reps = exercise.value("repetitions").toArray();
                        auto rep = reps.first().toObject();
                        if (bad.isUndefined()) rep.remove(key);
                        else rep.insert(key, bad);
                        reps.replace(0, rep);
                        exercise.insert("repetitions", reps);
                    } else {
                        if (bad.isUndefined()) exercise.remove(key);
                        else exercise.insert(key, bad);
                    }
                    exercises.replace(0, exercise);
                    entry.insert("exercises", exercises);
                    const auto payload = QJsonDocument(QJsonArray{entry}).toJson();
                    const auto path = temporary.filePath(QStringLiteral("bad_index_%1.json").arg(caseNumber++));
                    QFile file(path);
                    assert(file.open(QIODevice::WriteOnly));
                    assert(file.write(payload) == payload.size());
                    file.close();
                    TrainingAnalyticsWidget analytics;
                    analytics.setHistoryFilePath(path);
                    QJsonObject recovered;
                    assert(!analytics.recoverPendingSession(recovered));
                    assert(recovered.isEmpty() && analytics.currentStats().isEmpty());
                    assert(!analytics.beginSession());
                    assert(!analytics.saveSessionCheckpoint());
                    assert(file.open(QIODevice::ReadOnly));
                    assert(file.readAll() == payload);
                }
            }
        }
        assert(caseNumber == 26);
    }

    // A corrupt new patient's history must never expose or recover the
    // previously loaded patient's in-progress session.
    {
        const QString corruptPath = temporary.filePath(QStringLiteral("other_patient.json"));
        QFile corrupt(corruptPath);
        assert(corrupt.open(QIODevice::WriteOnly));
        assert(corrupt.write("{invalid json") == 13);
        corrupt.close();

        TrainingAnalyticsWidget analytics;
        analytics.setHistoryFilePath(historyPath);
        bool hasPreviousRows = false;
        for (auto* table : analytics.findChildren<QTableWidget*>()) {
            if (table->columnCount() == 10 && table->rowCount() > 0) hasPreviousRows = true;
        }
        assert(hasPreviousRows);
        analytics.setHistoryFilePath(corruptPath);
        for (auto* table : analytics.findChildren<QTableWidget*>())
            if (table->columnCount() == 10) assert(table->rowCount() == 0);
        QJsonObject recovered;
        assert(!analytics.recoverPendingSession(recovered));
        assert(recovered.isEmpty() && analytics.currentStats().isEmpty());
        assert(!analytics.beginSession());
        assert(!analytics.saveSessionCheckpoint());
        assert(corrupt.open(QIODevice::ReadOnly));
        assert(corrupt.readAll() == QByteArray("{invalid json"));
    }

    // BF-096: rejected records remain inspectable, but never become plotted measurements.
    {
        TrainingAnalyticsWidget analytics;
        analytics.setHistoryFilePath(temporary.filePath(QStringLiteral("quality.json")));
        ExerciseStats stats;
        stats.exerciseName = QStringLiteral("Quality");
        TrainingRepetitionRecord good, bad, last;
        good.seriesIndex = bad.seriesIndex = last.seriesIndex = 1;
        good.repetitionIndex = 1; bad.repetitionIndex = 2; last.repetitionIndex = 3;
        good.measurement = {100, 200, 100, 50, 60.0, 30.0, 3,
                            {{100, 0.0}, {150, 60.0}, {200, 0.0}}};
        bad.measurement = good.measurement;
        bad.measurement.peakForceN = 1000000.0; // contradicts the recorded trace
        last.measurement = good.measurement;
        stats.repetitions = {good, bad, last};
        stats.series.append(biofeedback::training::summarizeSeries(
            {good.measurement, bad.measurement, last.measurement}, 50.0));
        analytics.setStats({stats});
        bool foundTable = false;
        for (auto* table : analytics.findChildren<QTableWidget*>()) {
            if (table->columnCount() != 9 || !table->horizontalHeaderItem(8) ||
                table->horizontalHeaderItem(8)->text() != QStringLiteral("Jakość rekordu")) continue;
            assert(table->rowCount() == 3);
            assert(table->item(0, 8)->text() == QStringLiteral("Prawidłowy"));
            assert(table->item(1, 8)->text() == QStringLiteral("Wykluczony"));
            assert(table->item(2, 8)->text() == QStringLiteral("Prawidłowy"));
            foundTable = true;
        }
        assert(foundTable);
        int peakPoints = 0, traceCount = 0;
        bool foundPeak = false, foundTrace = false;
        for (auto* view : analytics.findChildren<QtCharts::QChartView*>()) {
            const auto title = view->chart()->title();
            if (title.startsWith(QStringLiteral("Siła szczytowa"))) {
                foundPeak = true;
                for (auto* abstractSeries : view->chart()->series()) {
                    auto* xy = qobject_cast<QtCharts::QXYSeries*>(abstractSeries);
                    assert(xy);
                    for (const auto& point : xy->pointsVector()) {
                        assert(point.x() == 1.0 || point.x() == 3.0);
                        assert(point.y() == 60.0);
                        ++peakPoints;
                    }
                }
            } else if (title.startsWith(QStringLiteral("Przebieg siły"))) {
                foundTrace = true;
                traceCount = view->chart()->series().size();
            }
            for (auto* axis : view->chart()->axes(Qt::Vertical)) {
                if (auto* valueAxis = qobject_cast<QtCharts::QValueAxis*>(axis))
                    assert(valueAxis->max() < 1000.0);
            }
        }
        assert(foundPeak && foundTrace && peakPoints == 2 && traceCount == 2);
    }

    // Missing numeric fields in a legacy summary must never look like zeros.
    {
        const auto path = temporary.filePath(QStringLiteral("history-missing-summary.json"));
        QFile file(path);
        assert(file.open(QIODevice::WriteOnly));
        assert(file.write(QJsonDocument(QJsonArray{
            QJsonObject{{"saved_at", "fixture"}, {"duration_seconds", 0},
                        {"exercise_count", -1}, {"maximum_peak_force_n", 0.0}}
        }).toJson()) > 0);
        file.close();
        tab::TrainingAnalyticsWidget viewer;
        viewer.setHistoryFilePath(path);
        bool found = false;
        for (auto* table : viewer.findChildren<QTableWidget*>()) {
            if (table->columnCount() != 10) continue;
            assert(table->rowCount() == 1);
            assert(table->item(0, 2)->text() == QStringLiteral("0"));
            assert(table->item(0, 3)->text() == QStringLiteral("Brak danych"));
            assert(table->item(0, 4)->text() == QStringLiteral("Brak danych"));
            assert(table->item(0, 7)->text() == QStringLiteral("Brak danych"));
            assert(table->item(0, 8)->text() == QStringLiteral("0.00"));
            found = true;
        }
        assert(found);
    }
    // QChartView releases the previous chart when setChart is called.
    // Repeated training updates must destroy both old charts immediately.
    {
        TrainingAnalyticsWidget analytics;
        analytics.setHistoryFilePath(temporary.filePath(QStringLiteral("chart-lifetime.json")));
        const auto views = analytics.findChildren<QtCharts::QChartView*>();
        assert(views.size() == 2);
        for (int i = 0; i < 10; ++i) {
            QVector<QPointer<QtCharts::QChart>> oldCharts;
            for (auto* view : views) oldCharts.append(QPointer<QtCharts::QChart>(view->chart()));
            analytics.setStats({makeStats(i % 3 + 1)});
            for (int index = 0; index < views.size(); ++index) {
                assert(oldCharts.at(index).isNull());
                assert(views.at(index)->chart() != nullptr);
            }
        }
    }
    return 0;
}
