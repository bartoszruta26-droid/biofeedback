#include "tab/OutlineTab.hpp"
#include <QApplication>
#include <QEvent>
#include <QTemporaryDir>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QStringList>
#include <QVector>
#include <QTabWidget>
#include <QCheckBox>
#include <QDoubleSpinBox>
#include <QSettings>
#include <QTextDocument>
#include <QTimer>
#include <QMessageBox>
#include <QAbstractButton>
#include "gui/GraphWidget.hpp"
#include <cstdio>
#include <cstdlib>

#define REQUIRE(condition) do { if (!(condition)) { \
    std::fprintf(stderr, "Outline session regression failed at line %d: %s\n", __LINE__, #condition); \
    std::abort(); } } while (false)

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    QTemporaryDir root;
    REQUIRE(root.isValid());
    REQUIRE(QDir::setCurrent(root.path()));
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, root.path());
    {
        QSettings preferences(QSettings::IniFormat, QSettings::UserScope,
                              QStringLiteral("Biofeedback"), QStringLiteral("OutlineTab"));
        preferences.setFallbacksEnabled(false);
        preferences.setValue(QStringLiteral("graph/grid"), false);
        preferences.setValue(QStringLiteral("graph/values"), true);
        preferences.sync();
        REQUIRE(preferences.status() == QSettings::NoError);
    }
    {
        tab::OutlineTab preview;
        auto* analysis = preview.findChild<QTabWidget*>("forceAnalysisTabs");
        auto* metrics = preview.findChild<QTextBrowser*>("forceAnalysisMetrics");
        auto* timer = preview.findChild<QTimer*>("outlineGraphStatusTimer");
        auto* graph = preview.findChild<gui::GraphWidget*>();
        REQUIRE(analysis && metrics && timer && graph);
        preview.show();
        analysis->setCurrentIndex(1);
        REQUIRE(!metrics->isVisible());
        const auto initialText = metrics->toPlainText();
        const auto now = QDateTime::currentDateTime();
        graph->addDataPoint(3.0, now.addMSecs(-200));
        graph->addDataPoint(4.0, now.addMSecs(-100));
        graph->addDataPoint(5.0, now);
        // Dispatch the same connected status update without wall-clock sleeps.
        REQUIRE(QMetaObject::invokeMethod(timer, "timeout", Qt::DirectConnection));
        REQUIRE(metrics->toPlainText() == initialText);
        analysis->setCurrentIndex(0);
        REQUIRE(metrics->isVisible());
        REQUIRE(metrics->toPlainText().contains(QStringLiteral("Liczba próbek")));
        int changes = 0;
        QObject::connect(metrics->document(), &QTextDocument::contentsChanged, &preview, [&] { ++changes; });
        REQUIRE(QMetaObject::invokeMethod(timer, "timeout", Qt::DirectConnection));
        REQUIRE(changes == 0);
        preview.hide();
        graph->addDataPoint(6.0, now.addMSecs(100));
        REQUIRE(QMetaObject::invokeMethod(timer, "timeout", Qt::DirectConnection));
        REQUIRE(changes == 0);
        preview.show();
        REQUIRE(QMetaObject::invokeMethod(timer, "timeout", Qt::DirectConnection));
        REQUIRE(changes > 0);

        // A comparison is a snapshot, not part of the live metrics document.
        auto* compare = preview.findChild<QPushButton*>("compareForceSeries");
        auto* comparison = preview.findChild<QTextBrowser*>("forceSessionComparison");
        REQUIRE(compare && comparison && compare->isEnabled());
        compare->click();
        const auto report = comparison->toPlainText();
        REQUIRE(report.contains(QStringLiteral("Nałożono")));
        REQUIRE(!metrics->toPlainText().contains(QStringLiteral("Nałożono")));
        const int beforeRefresh = changes;
        graph->addDataPoint(7.0, now.addMSecs(200));
        REQUIRE(QMetaObject::invokeMethod(timer, "timeout", Qt::DirectConnection));
        REQUIRE(changes > beforeRefresh);
        REQUIRE(comparison->toPlainText() == report);
        compare->click();
        REQUIRE(comparison->toPlainText().count(QStringLiteral("Nałożono")) == 1);
        preview.setCurrentPatientContext(QStringLiteral("synthetic-comparison"), QStringLiteral("Synthetic"));
        REQUIRE(comparison->toPlainText().isEmpty());
    }
    QJsonArray exercises;
    int index = 0;
    for (const QString& game : {QStringLiteral("sin_game"), QStringLiteral("pong"), QStringLiteral("scored_earth")}) {
        ++index;
        exercises.append(QJsonObject{
            {QStringLiteral("id"), QString::number(index)},
            {QStringLiteral("name"), QStringLiteral("Test exercise %1").arg(index)},
            {QStringLiteral("gameId"), game}
        });
    }
    const QJsonObject plan{{QStringLiteral("id"), QStringLiteral("test-outline")},
                           {QStringLiteral("name"), QStringLiteral("Synthetic outline")},
                           {QStringLiteral("exercises"), exercises}};
    const QString filename = root.filePath(QStringLiteral("plan.json"));
    QFile f(filename);
    REQUIRE(f.open(QIODevice::WriteOnly));
    REQUIRE(f.write(QJsonDocument(plan).toJson()) > 0);
    f.close();

    tab::OutlineTab outline;
    auto* settings = outline.findChild<QTabWidget*>("outlineSettingsTabs");
    auto* controls = outline.findChild<QGroupBox*>("outlineSessionControls");
    auto* graphSettings = outline.findChild<QWidget*>("outlineGraphSettings");
    auto* start = outline.findChild<QPushButton*>("outlineStart");
    auto* stop = outline.findChild<QPushButton*>("outlineStop");
    auto* pause = outline.findChild<QPushButton*>("outlinePause");
    auto* video = outline.findChild<QPushButton*>("outlineVideo");
    REQUIRE(video && video->accessibleDescription() ==
        QStringLiteral("Otwiera dostępny film dla wybranego ćwiczenia w systemowym odtwarzaczu."));
    auto* clear = outline.findChild<QPushButton*>("outlineGraphClear");
    auto* exportGraph = outline.findChild<QPushButton*>("outlineGraphExport");
    auto* saveSeries = outline.findChild<QPushButton*>("saveForceSeries");
    auto* compareSeries = outline.findChild<QPushButton*>("compareForceSeries");
    REQUIRE(saveSeries && compareSeries);
    auto* range = outline.findChild<QComboBox*>("outlineGraphTimeRange");
    auto* automatic = outline.findChild<QCheckBox*>("outlineGraphAutoScale");
    auto* minY = outline.findChild<QDoubleSpinBox*>("outlineGraphYMin");
    auto* maxY = outline.findChild<QDoubleSpinBox*>("outlineGraphYMax");
    auto* graph = outline.findChild<gui::GraphWidget*>();
    auto* grid = outline.findChild<QCheckBox*>("outlineGraphGrid");
    auto* values = outline.findChild<QCheckBox*>("outlineGraphValues");
    auto* resetView = outline.findChild<QPushButton*>("outlineGraphResetView");
    REQUIRE(range && grid && values && resetView);
    REQUIRE(range->accessibleDescription() == QStringLiteral("Zmiana okna bufora jest dostępna tylko poza sesją, gdy wykres nie zawiera próbek."));
    REQUIRE(resetView->accessibleDescription() == QStringLiteral("Przywróć siatkę, etykiety i autoskalowanie. Nie zmienia okna bufora i nie usuwa próbek."));
    REQUIRE(!grid->isChecked() && values->isChecked());
    resetView->click();
    REQUIRE(grid->isChecked() && !values->isChecked());
    REQUIRE(grid->accessibleDescription() == grid->toolTip());
    REQUIRE(grid->toolTip() == QStringLiteral("Pokazuje linie pomocnicze wykresu. Program zapamiętuje wybór."));
    REQUIRE(values->accessibleDescription() == values->toolTip());
    REQUIRE(values->toolTip() == QStringLiteral("Pokazuje etykiety liczbowe na wykresie. Nie zmienia próbek; program zapamiętuje wybór."));
    {
        QSettings preferences(QSettings::IniFormat, QSettings::UserScope,
                              QStringLiteral("Biofeedback"), QStringLiteral("OutlineTab"));
        preferences.setFallbacksEnabled(false);
        preferences.sync();
        REQUIRE(preferences.value(QStringLiteral("graph/grid")).toBool());
        REQUIRE(!preferences.value(QStringLiteral("graph/values")).toBool());
    }
    REQUIRE(settings && controls && graphSettings && start && stop && pause && video && clear && exportGraph && range && automatic && minY && maxY && graph);
    REQUIRE(start->property("buttonRole").toString() == "primary");
    REQUIRE(stop->property("buttonRole").toString() == "stop");
    REQUIRE(pause->property("buttonRole").toString() == "secondary");
    REQUIRE(clear->property("buttonRole").toString() == "destructive");
    REQUIRE(exportGraph->property("buttonRole").toString() == "secondary");
    REQUIRE(exportGraph->accessibleDescription() == QStringLiteral("Zapisz próbki znajdujące się w buforze wykresu, nie całą sesję"));
    REQUIRE(clear->accessibleDescription() == QStringLiteral("Usuń niezapisane próbki z bufora wykresu; nie usuwa zapisanych sesji"));
    REQUIRE(!settings->isAncestorOf(controls));
    REQUIRE(settings->indexOf(graphSettings) >= 0);
    REQUIRE(graphSettings->isAncestorOf(range) && graphSettings->isAncestorOf(automatic));
    REQUIRE(!start->isEnabled() && !stop->isEnabled() && !pause->isEnabled());
    REQUIRE(!video->isEnabled() && !clear->isEnabled() && !exportGraph->isEnabled());
    REQUIRE(!saveSeries->isEnabled() && !compareSeries->isEnabled());
    range->setCurrentIndex(range->findData(60));
    REQUIRE(graph->timeRange() == 60);
    automatic->click();
    REQUIRE(!graph->isAutoScaling() && minY->isEnabled() && maxY->isEnabled());
    minY->setValue(minY->maximum());
    REQUIRE(minY->value() < maxY->value());

    // Save visual preferences while the rolling window and Y mode are
    // non-default; reopening a card must restore only grid and value labels.
    grid->click();
    values->click();
    {
        QSettings stored(QSettings::IniFormat, QSettings::UserScope,
                         QStringLiteral("Biofeedback"), QStringLiteral("OutlineTab"));
        stored.setFallbacksEnabled(false);
        stored.sync();
        const QStringList expectedKeys{QStringLiteral("graph/grid"), QStringLiteral("graph/values")};
        auto actualKeys = stored.allKeys();
        actualKeys.sort();
        REQUIRE(stored.status() == QSettings::NoError && actualKeys == expectedKeys);

        tab::OutlineTab reopened;
        const auto* reopenedGrid = reopened.findChild<QCheckBox*>("outlineGraphGrid");
        const auto* reopenedValues = reopened.findChild<QCheckBox*>("outlineGraphValues");
        const auto* reopenedGraph = reopened.findChild<gui::GraphWidget*>();
        REQUIRE(reopenedGrid && reopenedValues && reopenedGraph);
        REQUIRE(!reopenedGrid->isChecked() && reopenedValues->isChecked());
        REQUIRE(reopenedGraph->timeRange() == 30 && reopenedGraph->isAutoScaling());
    }
    REQUIRE(graph->timeRange() == 60 && !graph->isAutoScaling());
    grid->click();
    values->click();
    automatic->click();
    REQUIRE(graph->isAutoScaling() && !minY->isEnabled() && !maxY->isEnabled());
    REQUIRE(outline.loadOutlineFromFile(filename));
    REQUIRE(start->isEnabled() && !video->isEnabled());
    outline.nextExercise();
    const QString emptyDirectory = root.filePath(QStringLiteral("empty-outlines"));
    REQUIRE(QDir().mkpath(emptyDirectory));
    outline.loadOutlines(emptyDirectory);
    REQUIRE(!start->isEnabled() && !video->isEnabled());
    REQUIRE(!outline.isSessionActive());
    // The rebuilt list starts with its placeholder, even when it contains plans.
    outline.loadOutlines(root.path());
    REQUIRE(!start->isEnabled() && !video->isEnabled());
    REQUIRE(outline.loadOutlineFromFile(filename));
    REQUIRE(start->isEnabled() && !video->isEnabled());
    auto* previousControl = outline.findChild<QPushButton*>("outlinePrevious");
    REQUIRE(previousControl && !previousControl->isEnabled());
    REQUIRE(previousControl->accessibleDescription() ==
            QStringLiteral("Przechodzi do poprzedniego ćwiczenia w tym samym konspekcie."));
    int navigatedIndex = -1;
    const auto previousNavigation = QObject::connect(&outline, &tab::OutlineTab::exerciseChanged,
        &outline, [&](int index, const tab::ExerciseData&) { navigatedIndex = index; });
    outline.nextExercise();
    REQUIRE(navigatedIndex == 1 && previousControl->isEnabled());
    previousControl->click();
    REQUIRE(navigatedIndex == 0 && !previousControl->isEnabled());
    REQUIRE(!outline.isSessionActive());
    QObject::disconnect(previousNavigation);
    QStringList starts;
    QVector<bool> pauses;
    QVector<int> completed;
    QVector<int> scores;
    int ended = 0;
    int finalCount = -1;
    QObject::connect(&outline, &tab::OutlineTab::requestGameStart, &outline,
        [&](const QString& id, const tab::ExerciseData&) { starts.append(id); });
    QObject::connect(&outline, &tab::OutlineTab::requestGamePause, &outline,
        [&](bool pause) { pauses.append(pause); });
    QObject::connect(&outline, &tab::OutlineTab::exerciseCompleted, &outline,
        [&](int i, int score) { completed.append(i); scores.append(score); });
    QObject::connect(&outline, &tab::OutlineTab::sessionEnded, &outline,
        [&](int n) { ++ended; finalCount = n; });

    QString displayedGame;
    QObject::connect(&outline, &tab::OutlineTab::exerciseChanged, &outline,
        [&](int, const tab::ExerciseData& exercise) { displayedGame = exercise.gameId; });
    outline.setGameForCurrentExercise(QStringLiteral("archer_force"));
    for (const int invalid : {-1, 1000000}) {
        REQUIRE(QMetaObject::invokeMethod(&outline, "onGameSelectionChanged", Qt::DirectConnection, Q_ARG(int, invalid)));
        REQUIRE(QMetaObject::invokeMethod(&outline, "updateExerciseDisplay", Qt::DirectConnection));
        REQUIRE(displayedGame == QStringLiteral("archer"));
    }
    outline.setGameForCurrentExercise(QString());
    REQUIRE(QMetaObject::invokeMethod(&outline, "updateExerciseDisplay", Qt::DirectConnection));
    REQUIRE(displayedGame.isEmpty());
    outline.setGameForCurrentExercise(QStringLiteral("archer_force"));
    graph->addDataPoint(3.0);
    const int buffered = graph->dataPointCount();
    REQUIRE(buffered > 0);
    const auto verifyWheelRetention = [&] {
        const auto revision = graph->dataRevision();
        const int count = graph->dataPointCount();
        for (const int delta : {120, -120}) {
            QWheelEvent wheel(QPointF(100, 100), QPointF(100, 100), QPoint(), QPoint(0, delta),
                              Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
            QApplication::sendEvent(graph, &wheel);
            REQUIRE(graph->timeRange() == 60 && range->currentData().toInt() == 60);
            REQUIRE(graph->dataPointCount() == count && graph->dataRevision() == revision);
        }
    };
    verifyWheelRetention();
    // Even before the periodic button update, the handler refuses a
    // potentially destructive buffer change.
    range->setCurrentIndex(range->findData(10));
    REQUIRE(graph->timeRange() == 60 && graph->dataPointCount() == buffered);
    REQUIRE(range->currentData().toInt() == 60);
    REQUIRE(automatic->toolTip() == QStringLiteral("Zmienia tylko skalę pionową. Wyłącz, aby ręcznie ustawić minimum i maksimum osi Y."));
    REQUIRE(automatic->accessibleDescription() == automatic->toolTip());
    const auto scaleRevision = graph->dataRevision();
    automatic->click();
    REQUIRE(!graph->isAutoScaling() && minY->isEnabled() && maxY->isEnabled());
    REQUIRE(graph->dataPointCount() == buffered && graph->dataRevision() == scaleRevision);
    automatic->click();
    REQUIRE(graph->isAutoScaling() && !minY->isEnabled() && !maxY->isEnabled());
    REQUIRE(graph->dataPointCount() == buffered && graph->dataRevision() == scaleRevision);
    grid->click();
    values->click();
    resetView->click();
    REQUIRE(graph->timeRange() == 60 && graph->dataPointCount() == buffered);
    REQUIRE(grid->isChecked() && !values->isChecked() && graph->isAutoScaling());
    start->click();
    REQUIRE(outline.isSessionActive());
    verifyWheelRetention();
    REQUIRE(!start->isEnabled() && stop->isEnabled() && pause->isEnabled());
    REQUIRE(!clear->isEnabled() && exportGraph->isEnabled() && !range->isEnabled());
    REQUIRE(!saveSeries->isEnabled() && !compareSeries->isEnabled());
    REQUIRE(starts.size() == 1 && starts.last() == QStringLiteral("archer"));
    auto* nextControl = outline.findChild<QPushButton*>("outlineNext");
    REQUIRE(nextControl);
    REQUIRE(nextControl->accessibleDescription() == QStringLiteral("Następne ćwiczenie"));
    REQUIRE(!outline.loadOutlineFromFile(filename));
    outline.setGameForCurrentExercise(QStringLiteral("galaga"));
    pause->click();
    REQUIRE(pauses.size() == 1 && pauses.last());
    REQUIRE(pause->text() == QStringLiteral("Wznów"));
    REQUIRE(pause->toolTip() == QStringLiteral("Wznów wstrzymaną sesję konspektu."));
    REQUIRE(pause->accessibleDescription() == pause->toolTip());
    outline.onGameFinished(99);
    REQUIRE(completed.isEmpty());
    pause->click();
    REQUIRE(pauses.size() == 2 && !pauses.last());
    REQUIRE(pause->text() == QStringLiteral("Pauza"));
    REQUIRE(pause->toolTip() == QStringLiteral("Wstrzymaj sesję konspektu bez jej kończenia."));
    REQUIRE(pause->accessibleDescription() == pause->toolTip());
    outline.onGameFinished(25);
    REQUIRE(completed.size() == 1 && completed.last() == 0 && scores.last() == 25);
    REQUIRE(starts.last() == QStringLiteral("pong"));

    outline.previousExercise();
    REQUIRE(starts.last() == QStringLiteral("archer"));
    outline.onGameFinished(70);
    REQUIRE(completed.size() == 1);
    REQUIRE(starts.last() == QStringLiteral("pong"));
    outline.nextExercise();
    REQUIRE(completed.size() == 2 && completed.last() == 1);
    REQUIRE(starts.last() == QStringLiteral("scorched_earth"));
    REQUIRE(nextControl->text() == QStringLiteral("Zakończ ćwiczenie"));
    REQUIRE(nextControl->toolTip() == QStringLiteral("Kończy ostatnie ćwiczenie i sesję konspektu."));
    REQUIRE(nextControl->accessibleDescription() == nextControl->toolTip());
    graph->addDataPoint(4.0);
    graph->addDataPoint(5.0);
    outline.nextExercise();
    REQUIRE(!outline.isSessionActive());
    REQUIRE(start->isEnabled() && !stop->isEnabled() && !pause->isEnabled());
    REQUIRE(clear->isEnabled());
    REQUIRE(completed.size() == 3 && completed.last() == 2);
    REQUIRE(ended == 1 && finalCount == 3);
    outline.stopSession();
    outline.onGameFinished(100);
    REQUIRE(ended == 1 && completed.size() == 3);
    REQUIRE(compareSeries->isEnabled() && !saveSeries->isEnabled());

    using biofeedback::measurement::MeasurementEngine;
    using biofeedback::measurement::MeasurementInput;
    auto engine = std::make_shared<MeasurementEngine>();
    outline.setMeasurementEngine(engine);
    outline.setCurrentPatientContext(QStringLiteral("synthetic-a"), QStringLiteral("A"));
    REQUIRE(graph->dataPointCount() == 0);
    MeasurementInput input;
    input.hasTimestamp = input.sensorValid = true;
    input.unit = "N";
    input.source = "synthetic-outline";
    input.value = 12.0;
    input.deviceTimestampMs = 1;
    REQUIRE(engine->ingest(input).isValid());
    QCoreApplication::sendPostedEvents(&outline, QEvent::MetaCall);
    REQUIRE(graph->dataPointCount() == 1);
    outline.setCurrentPatientContext(QStringLiteral("synthetic-a"), QStringLiteral("Updated name"));
    REQUIRE(graph->dataPointCount() == 1);
    input.deviceTimestampMs = 2;
    REQUIRE(engine->ingest(input).isValid()); // queued but not yet displayed
    outline.setCurrentPatientContext(QStringLiteral("synthetic-b"), QStringLiteral("B"));
    QCoreApplication::sendPostedEvents(&outline, QEvent::MetaCall);
    REQUIRE(graph->dataPointCount() == 0);
    input.deviceTimestampMs = 3;
    REQUIRE(engine->ingest(input).isValid());
    QCoreApplication::sendPostedEvents(&outline, QEvent::MetaCall);
    REQUIRE(graph->dataPointCount() == 1);
    outline.setCurrentPatientContext(QString(), QString());
    REQUIRE(graph->dataPointCount() == 0);

    // One queued drain per batch rather than one event per acquired sample.
    class DrainCounter final : public QObject {
    public:
        int calls{0};
        bool eventFilter(QObject* object, QEvent* event) override
        {
            if (event->type() == QEvent::MetaCall) ++calls;
            return QObject::eventFilter(object, event);
        }
    } counter;
    outline.setCurrentPatientContext(QStringLiteral("synthetic-batch"), QStringLiteral("Batch"));
    outline.installEventFilter(&counter);
    for (int i = 0; i < 600; ++i) {
        input.deviceTimestampMs = 4 + i;
        input.value = 20.0 + i % 7;
        REQUIRE(engine->ingest(input).isValid());
    }
    REQUIRE(graph->dataPointCount() == 0);
    for (int i = 0; i < 5; ++i)
        QCoreApplication::sendPostedEvents(&outline, QEvent::MetaCall);
    REQUIRE(graph->dataPointCount() == 600);
    REQUIRE(counter.calls == 3);
    const auto trace = graph->getData();
    for (int i = 0; i < trace.size(); ++i)
        REQUIRE(trace.at(i).value == 20.0 + i % 7);

    // Pending samples from a detached engine must not enter the graph.
    input.deviceTimestampMs = 604;
    REQUIRE(engine->ingest(input).isValid());
    outline.setMeasurementEngine(nullptr);
    QCoreApplication::sendPostedEvents(&outline, QEvent::MetaCall);
    REQUIRE(graph->dataPointCount() == 600);
    outline.setMeasurementEngine(engine);
    input.deviceTimestampMs = 605;
    REQUIRE(engine->ingest(input).isValid());
    QCoreApplication::sendPostedEvents(&outline, QEvent::MetaCall);
    REQUIRE(graph->dataPointCount() == 601);

    // A patient transition must retire an entire queued backlog without
    // scheduling extra drains or discarding a new patient's fresh sample.
    counter.calls = 0;
    for (int i = 0; i < 600; ++i) {
        input.deviceTimestampMs = 606 + i;
        REQUIRE(engine->ingest(input).isValid());
    }
    outline.setCurrentPatientContext(QStringLiteral("synthetic-next"), QStringLiteral("Next"));
    REQUIRE(graph->dataPointCount() == 0);
    input.deviceTimestampMs = 1206;
    input.value = 42.0;
    REQUIRE(engine->ingest(input).isValid());
    // Updating the display name for the same patient must preserve the queue.
    outline.setCurrentPatientContext(QStringLiteral("synthetic-next"), QStringLiteral("Renamed"));
    for (int i = 0; i < 5; ++i)
        QCoreApplication::sendPostedEvents(&outline, QEvent::MetaCall);
    REQUIRE(counter.calls == 1);
    REQUIRE(graph->dataPointCount() == 1);
    REQUIRE(graph->getData().constLast().value == 42.0);
    outline.removeEventFilter(&counter);

    // Reapplying the same engine must not discard queued samples.
    input.deviceTimestampMs = 1207;
    input.value = 43.0;
    REQUIRE(engine->ingest(input).isValid());
    outline.setMeasurementEngine(engine);
    QCoreApplication::sendPostedEvents(&outline, QEvent::MetaCall);
    REQUIRE(graph->dataPointCount() == 2);
    // Queue another sample inside the confirmation dialog, immediately before
    // accepting. The confirmed clear must retire this pending presentation.
    auto* clearStatusTimer = outline.findChild<QTimer*>("outlineGraphStatusTimer");
    REQUIRE(clearStatusTimer);
    REQUIRE(QMetaObject::invokeMethod(clearStatusTimer, "timeout", Qt::DirectConnection));
    REQUIRE(clear->isEnabled());
    QTimer::singleShot(0, &outline, [&] {
        auto* dialog = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
        REQUIRE(dialog);
        input.deviceTimestampMs = 1208;
        REQUIRE(engine->ingest(input).isValid());
        dialog->button(QMessageBox::Yes)->click();
    });
    clear->click();
    QCoreApplication::sendPostedEvents(&outline, QEvent::MetaCall);
    REQUIRE(graph->dataPointCount() == 0);
    input.deviceTimestampMs = 1209;
    input.value = 44.0;
    REQUIRE(engine->ingest(input).isValid());
    QCoreApplication::sendPostedEvents(&outline, QEvent::MetaCall);
    REQUIRE(graph->dataPointCount() == 1);
    REQUIRE(graph->getData().constLast().value == 44.0);
    // Cancelling the confirmation retains the displayed trace.
    REQUIRE(QMetaObject::invokeMethod(clearStatusTimer, "timeout", Qt::DirectConnection));
    REQUIRE(clear->isEnabled());
    QTimer::singleShot(0, &outline, [&] {
        auto* dialog = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
        REQUIRE(dialog && dialog->button(QMessageBox::No));
        dialog->button(QMessageBox::No)->click();
    });
    clear->click();
    REQUIRE(graph->dataPointCount() == 1 && graph->getData().constLast().value == 44.0);
    return 0;
}
