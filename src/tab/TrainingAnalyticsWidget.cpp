#include "tab/TrainingAnalyticsWidget.hpp"
#include "core/RuntimePaths.hpp"

#include <QHeaderView>
#include <QFontMetrics>
#include <QPushButton>
#include <QMessageBox>
#include <QFile>
#include <QFileInfo>
#include <QDateTime>
#include <QDir>
#include <QSaveFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QTabWidget>
#include <QVBoxLayout>
#include <QtCharts/QChart>
#include <QtCharts/QChartView>
#include <QtCharts/QLineSeries>
#include <QtCharts/QScatterSeries>
#include <QtCharts/QValueAxis>
#include <algorithm>
#include <cmath>
#include <limits>

namespace tab {

namespace {
// JSON numbers are doubles in Qt 5. Reject missing, fractional, negative and
// out-of-range values before conversion to an unsigned integral type.
template<typename UInt>
bool readUnsigned(const QJsonValue& value, UInt& output)
{
    static_assert(std::numeric_limits<UInt>::is_integer &&
                  !std::numeric_limits<UInt>::is_signed, "unsigned integer required");
    if (!value.isDouble()) return false;
    const double n = value.toDouble();
    if (!std::isfinite(n) || n < 0.0 || std::floor(n) != n ||
        n >= std::ldexp(1.0, std::numeric_limits<UInt>::digits)) return false;
    output = static_cast<UInt>(n);
    return true;
}

bool readNonnegativeInt(const QJsonValue& value, int& output)
{
    unsigned int number = 0;
    if (!readUnsigned(value, number) ||
        number > static_cast<unsigned int>(std::numeric_limits<int>::max())) return false;
    output = static_cast<int>(number);
    return true;
}

bool readFinite(const QJsonValue& value, double& output)
{
    if (!value.isDouble() || !std::isfinite(value.toDouble())) return false;
    output = value.toDouble();
    return true;
}
void configureResultColumns(QTableWidget* table)
{
    auto* header = table->horizontalHeader();
    header->setSectionResizeMode(QHeaderView::Interactive);
    header->setResizeContentsPrecision(100);
    header->setStretchLastSection(false);
    table->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    table->setTextElideMode(Qt::ElideRight);
    const QFontMetrics metrics(header->font());
    for (int column = 0; column < table->columnCount(); ++column) {
        const auto* heading = table->horizontalHeaderItem(column);
        if (heading) table->setColumnWidth(column,
            qBound(84, metrics.horizontalAdvance(heading->text()) + 32, 240));
    }
}
// QChartView transfers ownership of the new chart but releases the old one.
void replaceAnalyticsChart(QtCharts::QChartView* view, QtCharts::QChart* chart)
{
    auto* previous = view->chart();
    if (previous == chart) return;
    view->setChart(chart);
    delete previous;
}
} // namespace

TrainingAnalyticsWidget::TrainingAnalyticsWidget(QWidget* parent)
    : QWidget(parent) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(4, 4, 4, 4);
    m_summaryLabel = new QLabel(tr("Brak zarejestrowanych powtórzeń."), this);
    m_summaryLabel->setWordWrap(true);
    m_summaryLabel->setTextFormat(Qt::PlainText);
    m_summaryLabel->setAccessibleName(tr("Podsumowanie sesji treningowej"));
    layout->addWidget(m_summaryLabel);
    m_saveHistoryButton = new QPushButton(tr("Zapisz sesję w historii"), this);
    m_saveHistoryButton->setEnabled(false);
    layout->addWidget(m_saveHistoryButton, 0, Qt::AlignLeft);
    connect(m_saveHistoryButton, &QPushButton::clicked,
            this, &TrainingAnalyticsWidget::saveCurrentSession);

    m_tabs = new QTabWidget(this);
    m_seriesTable = new QTableWidget(m_tabs);
    m_seriesTable->setAccessibleName(tr("Analiza serii treningowych"));
    m_seriesTable->setColumnCount(9);
    m_seriesTable->setHorizontalHeaderLabels({
        tr("Ćwiczenie"), tr("Seria"), tr("Powtórzenia"),
        tr("Śr. szczyt [N]"), tr("Maks. szczyt [N]"),
        tr("Śr. czas [ms]"), tr("Szczyt ≥ próg [%]"), tr("CV [%]"), tr("Wykluczone")
    });
    m_seriesTable->horizontalHeaderItem(6)->setToolTip(
        tr("Odsetek prawidłowych rekordów, których szczyt siły osiągnął dolny próg. "
           "Nie uwzględnia górnej granicy ani czasu utrzymania; nie jest oceną bezpieczeństwa klinicznego."));
    m_seriesTable->horizontalHeaderItem(8)->setToolTip(
        tr("Liczba rekordów wykluczonych z agregacji z powodu niespójnych danych."));
    m_repetitionTable = new QTableWidget(m_tabs);
    m_repetitionTable->setAccessibleName(tr("Wyniki powtórzeń treningowych"));
    m_repetitionTable->setColumnCount(9);
    m_repetitionTable->setHorizontalHeaderLabels({
        tr("Ćwiczenie"), tr("Seria"), tr("Powt."), tr("Szczyt [N]"),
        tr("Średnia [N]"), tr("Czas [ms]"), tr("Do szczytu [ms]"),
        tr("Próbki"), tr("Jakość rekordu")
    });
    m_repetitionTable->horizontalHeaderItem(8)->setToolTip(
        tr("Rekordy niespójne pozostają w tabeli, lecz są wykluczone z agregacji i wykresów."));
    for (auto* table : {m_seriesTable, m_repetitionTable}) {
        table->setEditTriggers(QAbstractItemView::NoEditTriggers);
        table->setSelectionBehavior(QAbstractItemView::SelectRows);
        table->setAlternatingRowColors(true);
        configureResultColumns(table);
        table->verticalHeader()->setVisible(false);
    }

    m_historyTable = new QTableWidget(m_tabs);
    m_historyTable->setAccessibleName(tr("Historia sesji treningowych"));
    m_historyTable->setColumnCount(10);
    m_historyTable->setHorizontalHeaderLabels({
        tr("Zapisano"), tr("Status"), tr("Sesja [s]"), tr("Aktywnie [s]"),
        tr("Ćwiczenia"), tr("Serie"), tr("Powtórzenia"),
        tr("Śr. szczyt [N]"), tr("Maks. [N]"), tr("Punkty gry")
    });
    m_historyTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_historyTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_historyTable->setAlternatingRowColors(true);
    configureResultColumns(m_historyTable);
    m_historyTable->verticalHeader()->setVisible(false);
    m_historyTable->setToolTip(tr("Aktywuj zapis dwuklikiem lub klawiszem Enter, aby odtworzyć szczegółowe wyniki."));
    connect(m_historyTable, &QTableWidget::cellActivated,
            this, &TrainingAnalyticsWidget::onHistoryEntryActivated);

    m_peakChart = new QtCharts::QChartView(m_tabs);
    m_peakChart->setRenderHint(QPainter::Antialiasing);
    m_peakChart->setMinimumHeight(260);
    m_forceTraceChart = new QtCharts::QChartView(m_tabs);
    m_forceTraceChart->setRenderHint(QPainter::Antialiasing);
    m_forceTraceChart->setMinimumHeight(260);
    m_tabs->addTab(m_peakChart, tr("Siła szczytowa"));
    m_tabs->addTab(m_forceTraceChart, tr("Przebieg siły"));
    m_tabs->addTab(m_seriesTable, tr("Analiza serii"));
    m_tabs->addTab(m_repetitionTable, tr("Powtórzenia"));
    m_tabs->addTab(m_historyTable, tr("Historia sesji"));
    layout->addWidget(m_tabs, 1);
    m_historyFilePath = QDir(biofeedback::runtime::appDataDirectory())
        .filePath(QStringLiteral("training_history.json"));
    loadHistory();
}

void TrainingAnalyticsWidget::setStats(const QVector<ExerciseStats>& stats, int durationSeconds,
                                         int activeDurationSeconds) {
    m_currentStats = stats;
    m_durationSeconds = durationSeconds;
    m_activeDurationSeconds = activeDurationSeconds;
    bool hasRepetitions = false;
    for (const auto& exercise : stats)
        hasRepetitions = hasRepetitions || !exercise.repetitions.isEmpty();
    m_saveHistoryButton->setEnabled(hasRepetitions && m_historyReadable && !m_sessionSaved && !m_sessionInProgress);
    rebuildSummary(stats);
    rebuildSeriesTable(stats);
    rebuildRepetitionTable(stats);
    rebuildPeakChart(stats);
    rebuildForceTraceChart(stats);
}

void TrainingAnalyticsWidget::setExecutionState(const QJsonObject& state) {
    m_executionState = state;
}

QVector<ExerciseStats> TrainingAnalyticsWidget::currentStats() const {
    return m_currentStats;
}

bool TrainingAnalyticsWidget::recoverPendingSession(QJsonObject& recoveredEntry) {
    if (!m_historyReadable || (!m_activeSessionHistoryFilePath.isEmpty() && !m_sessionSaved)) return false;
    for (int index = m_historyEntries.size() - 1; index >= 0; --index) {
        if (!m_historyEntries.at(index).isObject()) continue;
        const QJsonObject candidate = m_historyEntries.at(index).toObject();
        if (candidate.value("session_status").toString() != "in_progress" ||
            candidate.value("session_id").toString().isEmpty()) continue;
        int row = -1;
        for (int r = 0; r < m_historyTable->rowCount(); ++r) {
            const auto* item = m_historyTable->item(r, 0);
            if (item && item->data(Qt::UserRole).toInt() == index) { row = r; break; }
        }
        if (row < 0) continue;
        if (!restoreHistoryEntry(row)) {
            // Do not silently resume an older session or overwrite a malformed
            // pending checkpoint. The original file remains available for repair.
            m_historyReadable = false;
            m_saveHistoryButton->setEnabled(false);
            return false;
        }
        m_activeSessionId = candidate.value("session_id").toString();
        m_activeSessionHistoryFilePath = m_historyFilePath;
        m_executionState = candidate.value("execution_state").toObject();
        m_sessionSaved = false;
        m_sessionInProgress = true;
        recoveredEntry = candidate;
        return true;
    }
    return false;
}

void TrainingAnalyticsWidget::setSessionCompleted(bool completed) {
    m_sessionCompleted = completed;
}

void TrainingAnalyticsWidget::setHistoryFilePath(const QString& filePath) {
    const QString requestedPath = filePath.trimmed().isEmpty()
        ? QDir(biofeedback::runtime::appDataDirectory()).filePath(QStringLiteral("training_history.json"))
        : filePath;
    if (!m_activeSessionHistoryFilePath.isEmpty() && !m_sessionSaved) {
        // Do not mix a newly selected patient's history into the previous
        // patient's unsaved session file.
        m_pendingHistoryFilePath = requestedPath;
        return;
    }

    m_historyFilePath = requestedPath;
    m_historyReadable = true;
    m_currentStats.clear();
    m_durationSeconds = 0;
    m_executionState = QJsonObject();
    m_sessionInProgress = false;
    m_sessionSaved = false;
    setStats({}, 0);
    loadHistory();
}

bool TrainingAnalyticsWidget::beginSession() {
    if (!m_historyReadable) return false;
    // Never discard an unfinished session, including a session interrupted
    // before its first repetition. It must be persisted before a new one starts.
    if (!m_activeSessionHistoryFilePath.isEmpty() && !m_sessionSaved)
        return false;
    m_activeSessionHistoryFilePath = m_historyFilePath;
    m_activeSessionId = QUuid::createUuid().toString(QUuid::WithoutBraces);
    m_executionState = QJsonObject();
    m_sessionSaved = false;
    m_sessionInProgress = true;
    m_sessionCompleted = false;
    m_saveHistoryButton->setEnabled(false);
    return true;
}

void TrainingAnalyticsWidget::loadHistory() {
    // Never retain another patient's entries if reading the new file fails.
    m_historyEntries = QJsonArray();
    rebuildHistoryTable();
    const QString path = m_historyFilePath.isEmpty()
        ? QDir(biofeedback::runtime::appDataDirectory()).filePath(QStringLiteral("training_history.json"))
        : m_historyFilePath;
    QFile file(path);
    if (!file.exists()) {
        m_historyEntries = QJsonArray();
        rebuildHistoryTable();
        return;
    }
    if (!file.open(QIODevice::ReadOnly)) {
        m_historyReadable = false;
        m_saveHistoryButton->setEnabled(false);
        m_summaryLabel->setText(tr("Nie można odczytać lokalnej historii treningów."));
        return;
    }
    const QByteArray contents = file.readAll();
    const bool readOk = file.error() == QFileDevice::NoError;
    file.close();
    if (!readOk) {
        m_historyReadable = false;
        m_saveHistoryButton->setEnabled(false);
        m_summaryLabel->setText(tr("Nie można odczytać lokalnej historii treningów."));
        return;
    }
    QJsonParseError error;
    const QJsonDocument document = QJsonDocument::fromJson(contents, &error);
    if (error.error != QJsonParseError::NoError || !document.isArray()) {
        m_historyReadable = false;
        m_saveHistoryButton->setEnabled(false);
        m_summaryLabel->setText(tr("Historia treningów ma nieprawidłowy format. Plik zachowano bez zmian."));
        return;
    }
    m_historyEntries = document.array();
    rebuildHistoryTable();
}

void TrainingAnalyticsWidget::rebuildHistoryTable() {
    const QString missing = tr("Brak danych");
    const auto countText = [&](const QJsonValue& value) {
        int number = 0;
        return readNonnegativeInt(value, number) ? QString::number(number) : missing;
    };
    const auto forceText = [&](const QJsonValue& value) {
        double number = 0.0;
        return readFinite(value, number) ? QString::number(number, 'f', 2) : missing;
    };
    m_historyTable->setRowCount(0);
    for (int entryIndex = 0; entryIndex < m_historyEntries.size(); ++entryIndex) {
        const QJsonValue value = m_historyEntries.at(entryIndex);
        if (!value.isObject()) continue;
        const QJsonObject entry = value.toObject();
        const QStringList values = {
            entry.value("saved_at").toString(),
            entry.value("session_status").toString("legacy"),
            countText(entry.value("duration_seconds")),
            countText(entry.value("active_duration_seconds")),
            countText(entry.value("exercise_count")),
            countText(entry.value("series_count")),
            countText(entry.value("repetition_count")),
            forceText(entry.value("average_peak_force_n")),
            forceText(entry.value("maximum_peak_force_n")),
            countText(entry.value("game_points"))
        };
        const int row = m_historyTable->rowCount();
        m_historyTable->insertRow(row);
        for (int column = 0; column < values.size(); ++column) {
            auto* item = new QTableWidgetItem(values[column]);
            if (column == 0) {
                item->setData(Qt::UserRole, entryIndex);
                item->setToolTip(values[column]);
            } else if (column == 1) item->setToolTip(values[column]);
            m_historyTable->setItem(row, column, item);
        }
    }
}

void TrainingAnalyticsWidget::onHistoryEntryActivated(int row, int /*column*/) {
    restoreHistoryEntry(row);
}

bool TrainingAnalyticsWidget::restoreHistoryEntry(int row) {
    // Viewing a historical result must not replace the live unsaved session.
    if (!m_historyReadable || (!m_activeSessionHistoryFilePath.isEmpty() && !m_sessionSaved)) return false;
    const QTableWidgetItem* item = m_historyTable->item(row, 0);
    if (!item) return false;
    const int entryIndex = item->data(Qt::UserRole).toInt();
    if (entryIndex < 0 || entryIndex >= m_historyEntries.size()) return false;

    const QJsonValue value = m_historyEntries.at(entryIndex);
    if (!value.isObject()) return false;
    const QJsonObject entry = value.toObject();
    if (entry.value("schema_version").toInt() != 2 ||
        !entry.value("exercises").isArray()) {
        m_summaryLabel->setText(tr("Ten zapis ma starszy lub nieobsługiwany format. Zachowano go bez zmian."));
        return false;
    }
    const auto invalid = [this]() {
        m_summaryLabel->setText(tr("Nieprawidłowe dane sesji. Zachowano oryginalny zapis bez zmian."));
        return false;
    };

    // Restore into temporary values; malformed records must not partly replace
    // the currently displayed session or be converted into plausible zeros.
    QVector<ExerciseStats> restored;
    const QJsonArray exercises = entry.value("exercises").toArray();
    for (const QJsonValue& exerciseValue : exercises) {
        if (!exerciseValue.isObject()) return invalid();
        const QJsonObject object = exerciseValue.toObject();
        if (!object.value("series").isArray() || !object.value("repetitions").isArray()) return invalid();
        ExerciseStats exercise;
        exercise.exerciseName = object.value("exercise_name").toString();
        if (!readNonnegativeInt(object.value("completed_series"), exercise.completedSeries) ||
            !readNonnegativeInt(object.value("completed_repetitions"), exercise.completedReps))
            return invalid();
        if (!readFinite(object.value("average_peak_force_n"), exercise.avgPeakForce) ||
            !readFinite(object.value("maximum_peak_force_n"), exercise.maxPeakForce) ||
            !readFinite(object.value("average_time_to_peak_seconds"), exercise.avgReactionTime) ||
            !readFinite(object.value("consistency_score_percent"), exercise.consistencyScore))
            return invalid();
        exercise.gameScore = object.value("game_points").toInt();
        exercise.isCompleted = object.value("is_completed").toBool(false);

        const QJsonArray series = object.value("series").toArray();
        for (const QJsonValue& seriesValue : series) {
            if (!seriesValue.isObject()) return invalid();
            const QJsonObject seriesObject = seriesValue.toObject();
            biofeedback::training::SeriesSummary summary;
            if (!readUnsigned(seriesObject.value("repetition_count"), summary.repetitionCount))
                return invalid();
            // The exclusion count is optional in pre-BF-096 history files.
            if (seriesObject.contains("excluded_repetition_count") &&
                !readUnsigned(seriesObject.value("excluded_repetition_count"), summary.excludedRepetitionCount))
                return invalid();
            if (!readFinite(seriesObject.value("average_peak_force_n"), summary.averagePeakForceN) ||
                !readFinite(seriesObject.value("maximum_peak_force_n"), summary.maximumPeakForceN) ||
                !readFinite(seriesObject.value("average_duration_ms"), summary.averageDurationMs) ||
                !readFinite(seriesObject.value("average_time_to_peak_ms"), summary.averageTimeToPeakMs) ||
                !readFinite(seriesObject.value("target_achievement_percent"), summary.targetAchievementPercent) ||
                !readFinite(seriesObject.value("peak_force_cv_percent"), summary.peakForceCoefficientOfVariationPercent))
                return invalid();
            exercise.series.append(summary);
        }

        const QJsonArray repetitions = object.value("repetitions").toArray();
        for (const QJsonValue& repetitionValue : repetitions) {
            if (!repetitionValue.isObject()) return invalid();
            const QJsonObject repetitionObject = repetitionValue.toObject();
            TrainingRepetitionRecord record;
            if (!readNonnegativeInt(repetitionObject.value("series_index"), record.seriesIndex) ||
                !readNonnegativeInt(repetitionObject.value("repetition_index"), record.repetitionIndex) ||
                record.seriesIndex == 0 || record.repetitionIndex == 0)
                return invalid();
            if (!readUnsigned(repetitionObject.value("start_timestamp_ms"), record.measurement.startTimestampMs) ||
                !readUnsigned(repetitionObject.value("end_timestamp_ms"), record.measurement.endTimestampMs) ||
                !readUnsigned(repetitionObject.value("duration_ms"), record.measurement.durationMs) ||
                !readUnsigned(repetitionObject.value("time_to_peak_ms"), record.measurement.timeToPeakMs) ||
                !readUnsigned(repetitionObject.value("sample_count"), record.measurement.sampleCount) ||
                !readFinite(repetitionObject.value("peak_force_n"), record.measurement.peakForceN) ||
                !readFinite(repetitionObject.value("mean_force_n"), record.measurement.meanForceN) ||
                !repetitionObject.value("samples").isArray()) return invalid();
            const QJsonArray samples = repetitionObject.value("samples").toArray();
            for (const QJsonValue& sampleValue : samples) {
                if (!sampleValue.isObject()) return invalid();
                const QJsonObject sampleObject = sampleValue.toObject();
                biofeedback::training::ForceSample sample;
                if (!readUnsigned(sampleObject.value("timestamp_ms"), sample.timestampMs) ||
                    !readFinite(sampleObject.value("force_n"), sample.forceN)) return invalid();
                record.measurement.samples.push_back(sample);
            }
            exercise.repetitions.append(record);
        }
        restored.append(exercise);
    }

    m_currentStats = restored;
    m_durationSeconds = entry.value("duration_seconds").toInt();
    m_activeDurationSeconds = entry.value("active_duration_seconds").toInt();
    m_sessionCompleted = entry.value("session_status").toString() == "completed";
    m_sessionSaved = true;
    m_saveHistoryButton->setEnabled(false);
    rebuildSummary(restored);
    rebuildSeriesTable(restored);
    rebuildRepetitionTable(restored);
    rebuildPeakChart(restored);
    rebuildForceTraceChart(restored);
    m_summaryLabel->setText(tr("Odtworzona sesja z %1 | %2 ćwiczeń, %3 powtórzeń | %4 N średnio, %5 N maksymalnie")
        .arg(entry.value("saved_at").toString())
        .arg(entry.value("exercise_count").toInt())
        .arg(entry.value("repetition_count").toInt())
        .arg(entry.value("average_peak_force_n").toDouble(), 0, 'f', 2)
        .arg(entry.value("maximum_peak_force_n").toDouble(), 0, 'f', 2));
    return true;
}

void TrainingAnalyticsWidget::saveCurrentSession() {
    persistCurrentSession(true);
}

bool TrainingAnalyticsWidget::saveSessionAutomatically() {
    m_sessionInProgress = false;
    return persistCurrentSession(false, true);
}

bool TrainingAnalyticsWidget::saveSessionCheckpoint() {
    return persistCurrentSession(false, false);
}

bool TrainingAnalyticsWidget::persistCurrentSession(bool showFeedback, bool finalize) {
    int repetitions = 0, seriesCount = 0, gamePoints = 0, exerciseCount = 0;
    double weightedPeak = 0.0, maximumPeak = 0.0;
    for (const auto& exercise : m_currentStats) {
        if (!exercise.repetitions.isEmpty()) ++exerciseCount;
        repetitions += exercise.completedReps;
        seriesCount += exercise.completedSeries;
        gamePoints += exercise.gameScore;
        weightedPeak += exercise.avgPeakForce * exercise.completedReps;
        maximumPeak = std::max(maximumPeak, exercise.maxPeakForce);
    }
    if (!m_historyReadable) {
        if (showFeedback)
            QMessageBox::warning(this, tr("Historia treningów"),
                                 tr("Historia treningów jest niedostępna lub ma nieprawidłowy format."));
        return false;
    }

    QJsonObject entry;
    entry.insert("schema_version", 2);
    if (!m_activeSessionId.isEmpty()) entry.insert("session_id", m_activeSessionId);
    entry.insert("saved_at", QDateTime::currentDateTimeUtc().toString(Qt::ISODate));
    entry.insert("duration_seconds", m_durationSeconds);
    entry.insert("active_duration_seconds", m_activeDurationSeconds);
    if (!m_executionState.isEmpty()) entry.insert("execution_state", m_executionState);
    entry.insert("session_status", finalize
        ? (m_sessionCompleted ? "completed" : "interrupted") : "in_progress");
    entry.insert("exercise_count", exerciseCount);
    entry.insert("series_count", seriesCount);
    entry.insert("repetition_count", repetitions);
    entry.insert("average_peak_force_n", repetitions > 0 ? weightedPeak / repetitions : 0.0);
    entry.insert("maximum_peak_force_n", maximumPeak);
    entry.insert("game_points", gamePoints);

    // Persist the complete measured session, not only its summary row.
    QJsonArray exerciseEntries;
    for (const auto& exercise : m_currentStats) {
        QJsonObject exerciseEntry;
        exerciseEntry.insert("exercise_name", exercise.exerciseName);
        exerciseEntry.insert("completed_series", exercise.completedSeries);
        exerciseEntry.insert("completed_repetitions", exercise.completedReps);
        exerciseEntry.insert("average_peak_force_n", exercise.avgPeakForce);
        exerciseEntry.insert("maximum_peak_force_n", exercise.maxPeakForce);
        exerciseEntry.insert("average_time_to_peak_seconds", exercise.avgReactionTime);
        exerciseEntry.insert("consistency_score_percent", exercise.consistencyScore);
        exerciseEntry.insert("game_points", exercise.gameScore);
        exerciseEntry.insert("is_completed", exercise.isCompleted);

        QJsonArray seriesEntries;
        for (int index = 0; index < exercise.series.size(); ++index) {
            const auto& series = exercise.series[index];
            QJsonObject seriesEntry;
            seriesEntry.insert("series_index", index + 1);
            seriesEntry.insert("repetition_count", static_cast<double>(series.repetitionCount));
            seriesEntry.insert("excluded_repetition_count", static_cast<double>(series.excludedRepetitionCount));
            seriesEntry.insert("average_peak_force_n", series.averagePeakForceN);
            seriesEntry.insert("maximum_peak_force_n", series.maximumPeakForceN);
            seriesEntry.insert("average_duration_ms", series.averageDurationMs);
            seriesEntry.insert("average_time_to_peak_ms", series.averageTimeToPeakMs);
            seriesEntry.insert("target_achievement_percent", series.targetAchievementPercent);
            seriesEntry.insert("target_metric", QStringLiteral("peak_at_or_above_target"));
            seriesEntry.insert("peak_force_cv_percent", series.peakForceCoefficientOfVariationPercent);
            seriesEntries.append(seriesEntry);
        }
        exerciseEntry.insert("series", seriesEntries);

        QJsonArray repetitionEntries;
        for (const auto& record : exercise.repetitions) {
            const auto& measurement = record.measurement;
            QJsonObject repetitionEntry;
            repetitionEntry.insert("series_index", record.seriesIndex);
            repetitionEntry.insert("repetition_index", record.repetitionIndex);
            repetitionEntry.insert("start_timestamp_ms", static_cast<double>(measurement.startTimestampMs));
            repetitionEntry.insert("end_timestamp_ms", static_cast<double>(measurement.endTimestampMs));
            repetitionEntry.insert("duration_ms", static_cast<double>(measurement.durationMs));
            repetitionEntry.insert("time_to_peak_ms", static_cast<double>(measurement.timeToPeakMs));
            repetitionEntry.insert("peak_force_n", measurement.peakForceN);
            repetitionEntry.insert("mean_force_n", measurement.meanForceN);
            repetitionEntry.insert("sample_count", static_cast<double>(measurement.sampleCount));
            QJsonArray sampleEntries;
            for (const auto& sample : measurement.samples) {
                QJsonObject sampleEntry;
                sampleEntry.insert("timestamp_ms", static_cast<double>(sample.timestampMs));
                sampleEntry.insert("force_n", sample.forceN);
                sampleEntries.append(sampleEntry);
            }
            repetitionEntry.insert("samples", sampleEntries);
            repetitionEntries.append(repetitionEntry);
        }
        exerciseEntry.insert("repetitions", repetitionEntries);
        exerciseEntries.append(exerciseEntry);
    }
    entry.insert("exercises", exerciseEntries);

    QJsonArray updated;
    bool replacedActiveSession = false;
    for (const QJsonValue& previous : m_historyEntries) {
        if (!m_activeSessionId.isEmpty() && previous.isObject() &&
            previous.toObject().value("session_id").toString() == m_activeSessionId) {
            if (!replacedActiveSession) updated.append(entry);
            replacedActiveSession = true;
        } else {
            updated.append(previous);
        }
    }
    if (!replacedActiveSession) updated.append(entry);

    const QString path = !m_activeSessionHistoryFilePath.isEmpty()
        ? m_activeSessionHistoryFilePath
        : (m_historyFilePath.isEmpty()
            ? QDir(biofeedback::runtime::appDataDirectory()).filePath(QStringLiteral("training_history.json"))
            : m_historyFilePath);
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile file(path);
    const QByteArray payload = QJsonDocument(updated).toJson(QJsonDocument::Indented);
    if (!file.open(QIODevice::WriteOnly)) {
        m_saveHistoryButton->setEnabled(m_historyReadable && !m_sessionSaved && !m_sessionInProgress);
        if (showFeedback)
            QMessageBox::warning(this, tr("Historia treningów"),
                                 tr("Nie udało się otworzyć pliku historii: %1").arg(file.errorString()));
        return false;
    }
    if (file.write(payload) != payload.size() || !file.commit()) {
        m_saveHistoryButton->setEnabled(m_historyReadable && !m_sessionSaved);
        if (showFeedback)
            QMessageBox::warning(this, tr("Historia treningów"),
                                 tr("Nie udało się zapisać historii: %1").arg(file.errorString()));
        return false;
    }
    QFile::setPermissions(path, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    m_historyEntries = updated;
    m_sessionSaved = finalize;
    m_sessionInProgress = !finalize;
    if (finalize) {
        m_activeSessionHistoryFilePath.clear();
        m_activeSessionId.clear();
        m_executionState = QJsonObject();
    }
    if (finalize && !m_pendingHistoryFilePath.isEmpty()) {
        // Only a durable final save releases patient/session ownership.
        // Reset all displayed measurements when applying the deferred switch.
        const QString pending = m_pendingHistoryFilePath;
        m_pendingHistoryFilePath.clear();
        setHistoryFilePath(pending);
    } else {
        rebuildHistoryTable();
    }
    m_saveHistoryButton->setEnabled(false);
    if (showFeedback)
        QMessageBox::information(this, tr("Historia treningów"),
                                 tr("Pełny zapis sesji (ćwiczenia, serie i powtórzenia) zapisano lokalnie. Dane nie zawierają identyfikatora pacjenta."));
    return true;
}

void TrainingAnalyticsWidget::rebuildSummary(const QVector<ExerciseStats>& stats) {
    int exerciseCount = 0;
    int seriesCount = 0;
    int repetitionCount = 0;
    double peakSum = 0.0;
    double peakMaximum = 0.0;
    int gamePoints = 0;
    for (const auto& exercise : stats) {
        gamePoints += exercise.gameScore;
        if (exercise.completedReps > 0) ++exerciseCount;
        seriesCount += exercise.completedSeries;
        repetitionCount += exercise.completedReps;
        peakSum += exercise.avgPeakForce * exercise.completedReps;
        peakMaximum = std::max(peakMaximum, exercise.maxPeakForce);
    }
    const double average = repetitionCount > 0 ? peakSum / repetitionCount : 0.0;
    const QString missing = tr("Brak odczytu");
    const QString averageText = repetitionCount > 0 && std::isfinite(average)
        ? tr("%1 N").arg(average, 0, 'f', 2) : missing;
    const QString maximumText = repetitionCount > 0 && std::isfinite(peakMaximum)
        ? tr("%1 N").arg(peakMaximum, 0, 'f', 2) : missing;
    m_summaryLabel->setText(
        tr("Ćwiczenia z danymi: %1 | Ukończone serie: %2 | Powtórzenia: %3"
           "\nŚredni szczyt: %4 | Maksymalny szczyt: %5 | Punkty gier: %6")
            .arg(exerciseCount).arg(seriesCount).arg(repetitionCount)
            .arg(averageText).arg(maximumText).arg(gamePoints));
}

void TrainingAnalyticsWidget::rebuildSeriesTable(const QVector<ExerciseStats>& stats) {
    m_seriesTable->setRowCount(0);
    for (const auto& exercise : stats) {
        for (int index = 0; index < exercise.series.size(); ++index) {
            const auto& series = exercise.series[index];
            const int row = m_seriesTable->rowCount();
            m_seriesTable->insertRow(row);
            const QStringList values = {
                exercise.exerciseName, QString::number(index + 1),
                QString::number(series.repetitionCount),
                QString::number(series.averagePeakForceN, 'f', 2),
                QString::number(series.maximumPeakForceN, 'f', 2),
                QString::number(series.averageDurationMs, 'f', 0),
                QString::number(series.targetAchievementPercent, 'f', 1),
                QString::number(series.peakForceCoefficientOfVariationPercent, 'f', 1),
                QString::number(static_cast<qulonglong>(series.excludedRepetitionCount))
            };
            for (int column = 0; column < values.size(); ++column) {
                auto* cell = new QTableWidgetItem(values[column]);
                if (column == 0) cell->setToolTip(values[column]);
                m_seriesTable->setItem(row, column, cell);
            }
        }
    }
}

void TrainingAnalyticsWidget::rebuildRepetitionTable(const QVector<ExerciseStats>& stats) {
    m_repetitionTable->setRowCount(0);
    for (const auto& exercise : stats) {
        for (const auto& item : exercise.repetitions) {
            const auto& rep = item.measurement;
            const int row = m_repetitionTable->rowCount();
            m_repetitionTable->insertRow(row);
            const QStringList values = {
                exercise.exerciseName, QString::number(item.seriesIndex),
                QString::number(item.repetitionIndex),
                QString::number(rep.peakForceN, 'f', 2),
                QString::number(rep.meanForceN, 'f', 2),
                QString::number(rep.durationMs),
                QString::number(rep.timeToPeakMs),
                QString::number(rep.sampleCount),
                biofeedback::training::isValidRepetitionRecord(rep)
                    ? tr("Prawidłowy") : tr("Wykluczony")
            };
            for (int column = 0; column < values.size(); ++column) {
                auto* cell = new QTableWidgetItem(values[column]);
                if (column == 0) cell->setToolTip(values[column]);
                m_repetitionTable->setItem(row, column, cell);
            }
        }
    }
}

void TrainingAnalyticsWidget::rebuildPeakChart(const QVector<ExerciseStats>& stats) {
    auto* chart = new QtCharts::QChart();
    chart->setTitle(tr("Siła szczytowa w kolejnych powtórzeniach"));
    int maximumRepetitions = 0;
    double maximumForce = 0.0;
    for (const auto& exercise : stats) {
        if (exercise.repetitions.isEmpty()) continue;
        // A scatter plot preserves ordinal gaps without implying a measured
        // trajectory through excluded repetitions.
        auto* series = new QtCharts::QScatterSeries(chart);
        series->setName(exercise.exerciseName);
        for (int i = 0; i < exercise.repetitions.size(); ++i) {
            const auto& rep = exercise.repetitions[i].measurement;
            if (!biofeedback::training::isValidRepetitionRecord(rep)) continue;
            const double force = rep.peakForceN;
            series->append(i + 1, force);
            maximumForce = std::max(maximumForce, force);
        }
        maximumRepetitions = std::max(maximumRepetitions, exercise.repetitions.size());
        if (series->count() > 0) chart->addSeries(series);
        else delete series;
    }
    chart->legend()->setVisible(chart->series().size() > 1);
    if (chart->series().isEmpty())
        chart->setTitle(tr("Siła szczytowa — brak prawidłowych powtórzeń"));
    auto* axisX = new QtCharts::QValueAxis(chart);
    axisX->setTitleText(tr("Numer powtórzenia"));
    axisX->setRange(0, std::max(1, maximumRepetitions));
    axisX->setLabelFormat(QStringLiteral("%d"));
    axisX->setTickType(QtCharts::QValueAxis::TicksDynamic);
    axisX->setTickAnchor(0);
    axisX->setTickInterval(qMax(1, maximumRepetitions / 6 + (maximumRepetitions % 6 != 0)));
    auto* axisY = new QtCharts::QValueAxis(chart);
    axisY->setTitleText(tr("Siła [N]"));
    axisY->setRange(0.0, maximumForce > 0.0
        ? (maximumForce <= std::numeric_limits<double>::max() / 1.1
            ? maximumForce * 1.1 : maximumForce) : 1.0);
    chart->addAxis(axisX, Qt::AlignBottom);
    chart->addAxis(axisY, Qt::AlignLeft);
    for (auto* series : chart->series()) {
        series->attachAxis(axisX);
        series->attachAxis(axisY);
    }
    replaceAnalyticsChart(m_peakChart, chart);
}

void TrainingAnalyticsWidget::rebuildForceTraceChart(const QVector<ExerciseStats>& stats) {
    auto* chart = new QtCharts::QChart();
    chart->setTitle(tr("Przebieg siły w czasie — zapisane próbki powtórzeń"));
    int traceCount = 0;
    double maximumForce = 0.0;
    double maximumDuration = 0.0;

    for (const auto& exercise : stats) {
        for (const auto& item : exercise.repetitions) {
            const auto& repetition = item.measurement;
            if (repetition.samples.size() < 2 ||
                !biofeedback::training::isValidRepetitionRecord(repetition)) continue;
            auto* series = new QtCharts::QLineSeries(chart);
            series->setName(QString("%1 · S%2 · P%3")
                .arg(exercise.exerciseName).arg(item.seriesIndex).arg(item.repetitionIndex));
            const std::uint32_t start = repetition.samples.front().timestampMs;
            for (const auto& sample : repetition.samples) {
                const std::uint32_t elapsedMs = sample.timestampMs - start;
                const double elapsedSeconds = static_cast<double>(elapsedMs) / 1000.0;
                series->append(elapsedSeconds, sample.forceN);
                maximumDuration = std::max(maximumDuration, elapsedSeconds);
                maximumForce = std::max(maximumForce, sample.forceN);
            }
            chart->addSeries(series);
            ++traceCount;
        }
    }

    chart->legend()->setVisible(traceCount > 0 && traceCount <= 8);
    if (traceCount == 0)
        chart->setTitle(tr("Przebieg siły — brak zapisanych prawidłowych próbek"));
    else if (traceCount > 8)
        chart->setTitle(tr("Przebieg siły — %1 przebiegów (legenda ukryta)").arg(traceCount));
    auto* axisX = new QtCharts::QValueAxis(chart);
    axisX->setTitleText(tr("Czas od początku powtórzenia [s]"));
    axisX->setRange(0.0, maximumDuration > 0.0 ? maximumDuration : 1.0);
    auto* axisY = new QtCharts::QValueAxis(chart);
    axisY->setTitleText(tr("Siła [N]"));
    axisY->setRange(0.0, maximumForce > 0.0
        ? (maximumForce <= std::numeric_limits<double>::max() / 1.1
            ? maximumForce * 1.1 : maximumForce) : 1.0);
    chart->addAxis(axisX, Qt::AlignBottom);
    chart->addAxis(axisY, Qt::AlignLeft);
    for (auto* series : chart->series()) {
        series->attachAxis(axisX);
        series->attachAxis(axisY);
    }
    replaceAnalyticsChart(m_forceTraceChart, chart);
}

} // namespace tab
