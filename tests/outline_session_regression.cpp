#include "tab/OutlineTab.hpp"
#include <QApplication>
#include <QTemporaryDir>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QStringList>
#include <QVector>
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
    REQUIRE(outline.loadOutlineFromFile(filename));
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

    outline.setGameForCurrentExercise(QStringLiteral("archer_force"));
    outline.startSession();
    REQUIRE(outline.isSessionActive());
    REQUIRE(starts.size() == 1 && starts.last() == QStringLiteral("archer"));
    REQUIRE(!outline.loadOutlineFromFile(filename));
    outline.setGameForCurrentExercise(QStringLiteral("galaga"));
    outline.pauseSession();
    REQUIRE(pauses.size() == 1 && pauses.last());
    outline.onGameFinished(99);
    REQUIRE(completed.isEmpty());
    outline.resumeSession();
    REQUIRE(pauses.size() == 2 && !pauses.last());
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
    outline.nextExercise();
    REQUIRE(!outline.isSessionActive());
    REQUIRE(completed.size() == 3 && completed.last() == 2);
    REQUIRE(ended == 1 && finalCount == 3);
    outline.stopSession();
    outline.onGameFinished(100);
    REQUIRE(ended == 1 && completed.size() == 3);
    return 0;
}
