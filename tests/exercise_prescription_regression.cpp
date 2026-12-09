#include "tab/ExercisePrescription.hpp"
#include <QJsonObject>
#include <cstdio>
#include <cstdlib>

#define REQUIRE(condition) do { if (!(condition)) { \
    std::fprintf(stderr, "Exercise prescription regression failed at %s:%d: %s\\n", __FILE__, __LINE__, #condition); \
    std::abort(); } } while (false)

int main()
{
    QString error;
    tab::ExercisePrescription legacy;
    REQUIRE(tab::ExercisePrescription::fromJson(QJsonObject{}, legacy, &error));
    REQUIRE(error.isEmpty());
    REQUIRE(legacy.orderIndex == -1);
    REQUIRE(legacy.setsTarget == 0 && legacy.repsTarget == 0);
    REQUIRE(legacy.holdSeconds == 0 && legacy.restSeconds == 0);
    REQUIRE(legacy.resistanceValue == 0.0 && legacy.rpeTarget == -1.0);
    REQUIRE(legacy.phase.isEmpty() && legacy.painPolicyId.isEmpty());

    // Legacy exercise objects keep their original fields and do not require
    // any of the new prescription keys.
    const QJsonObject legacyExercise{
        {QStringLiteral("id"), QStringLiteral("legacy-01")},
        {QStringLiteral("name"), QStringLiteral("Range of motion")},
        {QStringLiteral("durationSeconds"), 30},
        {QStringLiteral("targetRepetitions"), 10},
        {QStringLiteral("difficulty"), QStringLiteral("easy")}
    };
    tab::ExercisePrescription legacyWithOldFields;
    REQUIRE(tab::ExercisePrescription::fromJson(legacyExercise, legacyWithOldFields, &error));
    REQUIRE(legacyWithOldFields.setsTarget == 0);
    REQUIRE(legacyWithOldFields.repsTarget == 0);
    REQUIRE(legacyWithOldFields.rpeTarget == -1.0);

    const QJsonObject complete{
        {QStringLiteral("orderIndex"), 3},
        {QStringLiteral("phase"), QStringLiteral("strengthening")},
        {QStringLiteral("permittedRom"), QStringLiteral("0-90 deg")},
        {QStringLiteral("permittedLoad"), QStringLiteral("pain-free")},
        {QStringLiteral("setsTarget"), 3},
        {QStringLiteral("repsTarget"), 12},
        {QStringLiteral("holdSeconds"), 5},
        {QStringLiteral("restSeconds"), 45},
        {QStringLiteral("resistanceValue"), 2.5},
        {QStringLiteral("resistanceUnit"), QStringLiteral("kg")},
        {QStringLiteral("tempo"), QStringLiteral("3-1-2")},
        {QStringLiteral("rpeTarget"), 6.0},
        {QStringLiteral("painPolicyId"), QStringLiteral("pain-monitoring-v1")},
        {QStringLiteral("progressionRuleId"), QStringLiteral("linear-v1")}
    };
    tab::ExercisePrescription full;
    REQUIRE(tab::ExercisePrescription::fromJson(complete, full, &error));
    REQUIRE(full.orderIndex == 3 && full.setsTarget == 3 && full.repsTarget == 12);
    REQUIRE(full.holdSeconds == 5 && full.restSeconds == 45);
    REQUIRE(full.resistanceValue == 2.5 && full.rpeTarget == 6.0);
    REQUIRE(full.phase == QStringLiteral("strengthening"));
    REQUIRE(full.progressionRuleId == QStringLiteral("linear-v1"));

    tab::ExercisePrescription rejected;
    REQUIRE(!tab::ExercisePrescription::fromJson(
        QJsonObject{{QStringLiteral("setsTarget"), 101}}, rejected, &error));
    REQUIRE(!error.isEmpty());
    REQUIRE(!tab::ExercisePrescription::fromJson(
        QJsonObject{{QStringLiteral("rpeTarget"), 11.0}}, rejected, &error));
    REQUIRE(!tab::ExercisePrescription::fromJson(
        QJsonObject{{QStringLiteral("holdSeconds"), 1.5}}, rejected, &error));
    REQUIRE(!tab::ExercisePrescription::fromJson(
        QJsonObject{{QStringLiteral("phase"), 42}}, rejected, &error));
    // Failed parsing must not mutate a previously accepted prescription.
    const auto previous = full;
    REQUIRE(!tab::ExercisePrescription::fromJson(
        QJsonObject{{QStringLiteral("setsTarget"), 2}, {QStringLiteral("rpeTarget"), -1.0}}, full, &error));
    REQUIRE(full.setsTarget == previous.setsTarget && full.rpeTarget == previous.rpeTarget);
    REQUIRE(!tab::ExercisePrescription::fromJson(
        QJsonObject{{QStringLiteral("phase"), QString(257, QLatin1Char('x'))}}, full, &error));
    REQUIRE(!tab::ExercisePrescription::fromJson(
        QJsonObject{{QStringLiteral("setsTarget"), true}}, full, &error));
    REQUIRE(tab::ExercisePrescription::fromJson(QJsonObject{}, full, &error));
    REQUIRE(error.isEmpty() && full.orderIndex == -1 && full.rpeTarget == -1.0);
    // Legacy numeric fields must distinguish missing values from malformed data.
    for (const QString& key : {QStringLiteral("durationSeconds"),
                               QStringLiteral("targetRepetitions"),
                               QStringLiteral("estimatedDurationMinutes")}) {
        int value = 99;
        REQUIRE(tab::ExercisePrescription::readOptionalNonnegativeInteger(
            QJsonObject{}, key, value, &error));
        REQUIRE(value == 0 && error.isEmpty());
        REQUIRE(tab::ExercisePrescription::readOptionalNonnegativeInteger(
            QJsonObject{{key, 42}}, key, value, &error));
        REQUIRE(value == 42 && error.isEmpty());
        for (const QJsonValue& invalid : {QJsonValue(-1), QJsonValue(0.5),
                 QJsonValue(true), QJsonValue(QStringLiteral("42")),
                 QJsonValue(QJsonValue::Null), QJsonValue(2147483648.0)}) {
            REQUIRE(!tab::ExercisePrescription::readOptionalNonnegativeInteger(
                QJsonObject{{key, invalid}}, key, value, &error));
            REQUIRE(value == 42 && error.contains(key));
        }
        REQUIRE(tab::ExercisePrescription::readOptionalNonnegativeInteger(
            QJsonObject{{key, 0}}, key, value, &error));
        REQUIRE(value == 0 && error.isEmpty());
    }
    return 0;
}
