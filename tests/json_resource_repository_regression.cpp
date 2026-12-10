#include "data/JsonResourceRepository.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QLockFile>
#include <limits>
#include <QTemporaryDir>

#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cstdlib>
#include <iostream>

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    QTemporaryDir directory;
    assert(directory.isValid());

    const QString key = QStringLiteral("0123456789abcdef0123456789abcdef");
    const QString root = directory.filePath(QStringLiteral("shared-store"));
    biofeedback::data::JsonResourceRepository repository(root, key, true);
    assert(repository.isReady());

    QJsonObject patientPayload{
        {QStringLiteral("firstName"), QStringLiteral("Test")},
        {QStringLiteral("lastName"), QStringLiteral("Patient")},
        {QStringLiteral("pesel"), QStringLiteral("TEST-PATIENT-001")}
    };
    QJsonObject created;
    QString error;
    assert(repository.create(QStringLiteral("patients"), patientPayload, created, &error));
    const QString id = created.value(QStringLiteral("id")).toString();
    assert(!id.isEmpty());
    assert(created.value(QStringLiteral("version")).toInt() == 1);
    assert(created.value(QStringLiteral("pesel")).toString() == QStringLiteral("TEST-PATIENT-001"));

    // BF-RPI-C14: game result updates persist; stale writes leave the result intact.
    {
        const QString gameRoot = directory.filePath(QStringLiteral("game-result-roundtrip"));
        const QString collection = QStringLiteral("game-results");
        biofeedback::data::JsonResourceRepository games(gameRoot, key, true);
        QJsonObject payload{{QStringLiteral("game_id"), QStringLiteral("synthetic-game")},
                            {QStringLiteral("score"), 42}};
        QJsonObject saved, loaded, updated, rejected;
        assert(games.create(collection, payload, saved, &error));
        const auto gameId = saved.value(QStringLiteral("id")).toString();
        assert(!gameId.isEmpty() && saved.value(QStringLiteral("version")).toInt() == 1);
        assert(games.get(collection, gameId, loaded, &error) && loaded == saved);
        payload.insert(QStringLiteral("score"), 73);
        assert(games.update(collection, gameId, 1, payload, updated, &error));
        assert(updated.value(QStringLiteral("version")).toInt() == 2);
        assert(updated.value(QStringLiteral("score")).toInt() == 73);
        payload.insert(QStringLiteral("score"), 99);
        assert(!games.update(collection, gameId, 1, payload, rejected, &error));
        assert(games.get(collection, gameId, loaded, &error) && loaded == updated);
        biofeedback::data::JsonResourceRepository reopened(gameRoot, key, true);
        assert(reopened.get(collection, gameId, loaded, &error) && loaded == updated);
    }

    QJsonObject validMeasurement{
        {QStringLiteral("patient_id"), id},
        {QStringLiteral("sample_count"), 1},
        {QStringLiteral("source_client"), QStringLiteral("contract-test")}
    };
    QJsonObject measurement;
    assert(repository.create(QStringLiteral("measurements"), validMeasurement, measurement, &error));
    assert(measurement.value(QStringLiteral("patient_id")).toString() == id);

    // BF-186: a replay key is stable across repository instances and never
    // overwrites a different payload. Use an isolated encrypted store.
    {
        const QString replayRoot = directory.filePath(QStringLiteral("create-replay"));
        biofeedback::data::JsonResourceRepository first(replayRoot, key, true);
        const QString requestId = QStringLiteral("11111111-2222-4333-8444-555555555555");
        QJsonObject request{{QStringLiteral("client_request_id"), requestId},
                            {QStringLiteral("sample_count"), 1}};
        QJsonObject original, replayed;
        assert(first.create(QStringLiteral("measurements"), request, original, &error));
        assert(original.value(QStringLiteral("id")).toString() == requestId);
        biofeedback::data::JsonResourceRepository afterRestart(replayRoot, key, true);
        assert(afterRestart.create(QStringLiteral("measurements"), request, replayed, &error));
        assert(original == replayed);
        auto different = request;
        different.insert(QStringLiteral("sample_count"), 2);
        assert(!afterRestart.create(QStringLiteral("measurements"), different, replayed, &error));
        assert(error == QStringLiteral("IDEMPOTENCY_CONFLICT"));
        auto invalid = request;
        invalid.insert(QStringLiteral("client_request_id"), QStringLiteral("not-a-uuid"));
        assert(!afterRestart.create(QStringLiteral("measurements"), invalid, replayed, &error));
        assert(error == QStringLiteral("INVALID_CLIENT_REQUEST_ID"));
        assert(afterRestart.list(QStringLiteral("measurements"), &error).size() == 1);
        assert(afterRestart.update(QStringLiteral("measurements"), requestId, 1, different, replayed, &error));
        assert(!afterRestart.create(QStringLiteral("measurements"), request, replayed, &error));
        assert(error == QStringLiteral("IDEMPOTENCY_CONFLICT"));
    }

    QJsonObject trainingSessionPayload{
        {QStringLiteral("patient_id"), id},
        {QStringLiteral("exercise_name"), QStringLiteral("Contract test")}
    };
    QJsonObject trainingSession;
    assert(repository.create(QStringLiteral("training-sessions"), trainingSessionPayload,
                             trainingSession, &error));
    const QString trainingSessionId = trainingSession.value(QStringLiteral("id")).toString();

    QJsonObject validResult{
        {QStringLiteral("patient_id"), id},
        {QStringLiteral("training_session_id"), trainingSessionId},
        {QStringLiteral("completed_repetitions"), 1}
    };
    QJsonObject storedResult;
    assert(repository.create(QStringLiteral("training-results"), validResult, storedResult, &error));
    assert(storedResult.value(QStringLiteral("training_session_id")).toString() == trainingSessionId);


    // BF-248: linked results must carry the same patient context as the
    // session; two explicitly anonymous records remain supported.
    QJsonObject missingPatient = validResult;
    missingPatient.remove(QStringLiteral("patient_id"));
    QJsonObject rejectedResult;
    if (repository.create(QStringLiteral("training-results"), missingPatient,
                          rejectedResult, &error) ||
        error != QStringLiteral("PATIENT_TRAINING_SESSION_MISMATCH")) std::abort();
    const QString storedResultId = storedResult.value(QStringLiteral("id")).toString();
    if (repository.update(QStringLiteral("training-results"), storedResultId, 1,
                          missingPatient, rejectedResult, &error) ||
        error != QStringLiteral("PATIENT_TRAINING_SESSION_MISMATCH")) std::abort();
    QJsonObject anonymousSession, anonymousResult;
    if (!repository.create(QStringLiteral("training-sessions"),
                          QJsonObject{{QStringLiteral("exercise_name"), QStringLiteral("Anonymous")}},
                          anonymousSession, &error)) std::abort();
    const QString anonymousId = anonymousSession.value(QStringLiteral("id")).toString();
    QJsonObject anonymousPayload{{QStringLiteral("training_session_id"), anonymousId}};
    QJsonObject wrongContext = anonymousPayload;
    wrongContext.insert(QStringLiteral("patient_id"), id);
    if (repository.create(QStringLiteral("training-results"), wrongContext,
                          rejectedResult, &error) ||
        error != QStringLiteral("PATIENT_TRAINING_SESSION_MISMATCH")) std::abort();
    if (!repository.create(QStringLiteral("training-results"), anonymousPayload,
                          anonymousResult, &error)) std::abort();
    if (!repository.remove(QStringLiteral("training-results"),
                          anonymousResult.value(QStringLiteral("id")).toString(), 1, &error) ||
        !repository.remove(QStringLiteral("training-sessions"), anonymousId, 1, &error)) std::abort();

    QJsonObject orphanMeasurement{{QStringLiteral("patient_id"),
        QStringLiteral("00000000-0000-4000-8000-000000000001")}};
    QJsonObject rejectedMeasurement;
    assert(!repository.create(QStringLiteral("measurements"), orphanMeasurement,
                              rejectedMeasurement, &error));
    assert(error == QStringLiteral("PATIENT_NOT_FOUND"));

    const QString recordPath = QDir(root).filePath(
        QStringLiteral("patients/") + id + QStringLiteral(".json"));
    QFile encryptedFile(recordPath);
    assert(encryptedFile.open(QIODevice::ReadOnly));
    const QByteArray encryptedBytes = encryptedFile.readAll();
    assert(encryptedBytes.startsWith("BFENC:v1:"));
    assert(!encryptedBytes.contains("90010112345"));
    encryptedFile.close();
#ifndef Q_OS_WIN
    const auto forbiddenPermissions = QFileDevice::ReadGroup | QFileDevice::WriteGroup |
        QFileDevice::ExeGroup | QFileDevice::ReadOther | QFileDevice::WriteOther | QFileDevice::ExeOther;
    assert(!(QFile::permissions(recordPath) & forbiddenPermissions));
    // Simulate a legacy record with overly broad permissions.
    assert(QFile::setPermissions(recordPath, QFileDevice::ReadOwner | QFileDevice::WriteOwner |
        QFileDevice::ReadGroup | QFileDevice::ReadOther));
#endif

    biofeedback::data::JsonResourceRepository restarted(root, key, true);
    QJsonObject loaded;
    assert(restarted.get(QStringLiteral("patients"), id, loaded, &error));
    assert(loaded.value(QStringLiteral("lastName")).toString() == QStringLiteral("Patient"));

    const QJsonArray patients = restarted.list(QStringLiteral("patients"), &error);
    assert(patients.size() == 1);

    QJsonObject duplicatePatient{
        {QStringLiteral("firstName"), QStringLiteral("Duplicate")},
        {QStringLiteral("lastName"), QStringLiteral("Patient")},
        {QStringLiteral("pesel"), QStringLiteral("TEST-PATIENT-001")}
    };
    QJsonObject rejectedDuplicate;
    assert(!restarted.create(QStringLiteral("patients"), duplicatePatient, rejectedDuplicate, &error));
    assert(error == QStringLiteral("DUPLICATE_PATIENT_REFERENCE"));

    const QString currentIcfTimestamp = QStringLiteral("2026-11-10T10:00:00.000Z");
    const QString historicalIcfTimestamp = QStringLiteral("2026-10-10T10:00:00.000Z");
    const QString currentIcfId = QStringLiteral("icf-current-version-001");
    const QString historicalIcfId = QStringLiteral("icf-historical-version-001");
    const QJsonObject currentIcfAssessment{
        {QStringLiteral("id"), currentIcfId},
        {QStringLiteral("schema"), QStringLiteral("icf-functional-screening-v1")},
        {QStringLiteral("assessed_at"), currentIcfTimestamp},
        {QStringLiteral("responses"), QJsonObject{
            {QStringLiteral("b280"), QJsonObject{{QStringLiteral("qualifier"), 2}}}
        }}
    };
    const QJsonObject historicalIcfAssessment{
        {QStringLiteral("id"), historicalIcfId},
        {QStringLiteral("schema"), QStringLiteral("icf-functional-screening-v1")},
        {QStringLiteral("assessed_at"), historicalIcfTimestamp},
        {QStringLiteral("responses"), QJsonObject{
            {QStringLiteral("d450"), QJsonObject{{QStringLiteral("performance"), 1},
                                                  {QStringLiteral("capacity"), 2}}}
        }}
    };
    QJsonObject updatePayload{
        {QStringLiteral("firstName"), QStringLiteral("Updated")},
        {QStringLiteral("lastName"), QStringLiteral("Patient")},
        {QStringLiteral("pesel"), QStringLiteral("TEST-PATIENT-001")},
        {QStringLiteral("icf_assessment"), currentIcfAssessment},
        {QStringLiteral("icf_assessment_history"), QJsonArray{historicalIcfAssessment,
                                                               currentIcfAssessment}}
    };
    QJsonObject updated;
    assert(restarted.update(QStringLiteral("patients"), id, 1, updatePayload, updated, &error));
    assert(updated.value(QStringLiteral("version")).toInt() == 2);
#ifndef Q_OS_WIN
    assert(!(QFile::permissions(recordPath) & forbiddenPermissions));
#endif
    QJsonObject persistedUpdate;
    assert(restarted.get(QStringLiteral("patients"), id, persistedUpdate, &error));
    assert(persistedUpdate.value(QStringLiteral("version")).toInt() == 2);
    assert(!restarted.update(QStringLiteral("patients"), id, 1, updatePayload, updated, &error));
    assert(error == QStringLiteral("VERSION_CONFLICT"));

    assert(!restarted.remove(QStringLiteral("patients"), id, 2, &error));
    assert(error == QStringLiteral("PATIENT_HAS_REFERENCES"));
    assert(!restarted.remove(QStringLiteral("training-sessions"), trainingSessionId, 1, &error));
    assert(error == QStringLiteral("TRAINING_SESSION_HAS_RESULTS"));
    assert(restarted.remove(QStringLiteral("training-results"),
                            storedResult.value(QStringLiteral("id")).toString(), 1, &error));
    assert(restarted.remove(QStringLiteral("training-sessions"), trainingSessionId, 1, &error));
    assert(restarted.remove(QStringLiteral("measurements"),
                            measurement.value(QStringLiteral("id")).toString(), 1, &error));

    assert(!restarted.get(QStringLiteral("../patients"), id, loaded, &error));
    assert(error == QStringLiteral("UNSUPPORTED_COLLECTION"));
    assert(!restarted.get(QStringLiteral("patients"), QStringLiteral("../../users"), loaded, &error));
    assert(error == QStringLiteral("INVALID_RESOURCE_ID"));

    QJsonObject episodePayload{
        {QStringLiteral("patient_id"), id},
        {QStringLiteral("diagnosis_code"), QStringLiteral("M23.2")},
        {QStringLiteral("care_pathway"), QStringLiteral("conservative")}
    };
    QJsonObject episode;
    assert(restarted.create(QStringLiteral("rehabilitation-episodes"), episodePayload, episode, &error));
    const QString episodeId = episode.value(QStringLiteral("id")).toString();

    QJsonObject assessmentPayload{
        {QStringLiteral("patient_id"), id},
        {QStringLiteral("episode_id"), episodeId},
        {QStringLiteral("assessment_type"), QStringLiteral("baseline")},
        {QStringLiteral("icf_assessment_ref"), currentIcfId},
        {QStringLiteral("pain_nrs"), 0},
        {QStringLiteral("rom_degrees"), 0}
    };
    QJsonObject assessment;
    assert(restarted.create(QStringLiteral("rehabilitation-assessments"), assessmentPayload, assessment, &error));
    assert(assessment.value(QStringLiteral("pain_nrs")).toInt(-1) == 0);
    assert(assessment.value(QStringLiteral("rom_degrees")).toInt(-1) == 0);
    assert(assessment.value(QStringLiteral("icf_assessment_ref")).toString() == currentIcfId);

    QJsonObject historicalAssessmentPayload = assessmentPayload;
    historicalAssessmentPayload.insert(QStringLiteral("icf_assessment_ref"), historicalIcfId);
    QJsonObject historicalLinkedAssessment;
    assert(restarted.create(QStringLiteral("rehabilitation-assessments"), historicalAssessmentPayload,
                            historicalLinkedAssessment, &error));
    QJsonObject invalidIcfReferencePayload = assessmentPayload;
    invalidIcfReferencePayload.insert(QStringLiteral("icf_assessment_ref"),
                                      QStringLiteral("icf-nonexistent-version-999"));
    QJsonObject rejectedIcfReference;
    assert(!restarted.create(QStringLiteral("rehabilitation-assessments"), invalidIcfReferencePayload,
                             rejectedIcfReference, &error));
    assert(error == QStringLiteral("REHABILITATION_ICF_ASSESSMENT_NOT_FOUND"));
    // Timestamp collisions must not make a different assessment version resolve.
    QJsonObject collidingTimestamp = historicalIcfAssessment;
    collidingTimestamp.insert(QStringLiteral("assessed_at"), currentIcfTimestamp);
    QJsonObject collisionPatient = updated;
    collisionPatient.insert(QStringLiteral("icf_assessment_history"),
        QJsonArray{collidingTimestamp, historicalIcfAssessment, currentIcfAssessment});
    QJsonObject collisionUpdate;
    assert(restarted.update(QStringLiteral("patients"), id, 2, collisionPatient,
                             collisionUpdate, &error));
    QJsonObject wrongVersionPayload = assessmentPayload;
    wrongVersionPayload.insert(QStringLiteral("icf_assessment_ref"),
                               QStringLiteral("icf-wrong-version-same-timestamp"));
    QJsonObject rejectedWrongVersion;
    assert(!restarted.create(QStringLiteral("rehabilitation-assessments"), wrongVersionPayload,
                             rejectedWrongVersion, &error));
    assert(error == QStringLiteral("REHABILITATION_ICF_ASSESSMENT_NOT_FOUND"));
    // UUID-backed records must not silently fall back to a colliding timestamp.
    QJsonObject timestampOnlyReferencePayload = assessmentPayload;
    timestampOnlyReferencePayload.insert(QStringLiteral("icf_assessment_ref"), currentIcfTimestamp);
    QJsonObject rejectedTimestampOnlyReference;
    assert(!restarted.create(QStringLiteral("rehabilitation-assessments"), timestampOnlyReferencePayload,
                             rejectedTimestampOnlyReference, &error));
    assert(error == QStringLiteral("REHABILITATION_ICF_ASSESSMENT_NOT_FOUND"));

    QJsonObject invalidAssessmentType = assessmentPayload;
    invalidAssessmentType.insert(QStringLiteral("assessment_type"), QStringLiteral("unknown"));
    QJsonObject rejectedAssessmentType;
    assert(!restarted.create(QStringLiteral("rehabilitation-assessments"), invalidAssessmentType,
                             rejectedAssessmentType, &error));
    assert(error == QStringLiteral("INVALID_REHABILITATION_ASSESSMENT_TYPE"));

    QJsonObject invalidAssessment = assessmentPayload;
    invalidAssessment.insert(QStringLiteral("pain_nrs"), 11);
    QJsonObject rejectedAssessment;
    assert(!restarted.create(QStringLiteral("rehabilitation-assessments"), invalidAssessment,
                             rejectedAssessment, &error));
    assert(error == QStringLiteral("REHABILITATION_ASSESSMENT_VALUE_OUT_OF_RANGE"));
    QJsonObject emptyAssessment{
        {QStringLiteral("patient_id"), id},
        {QStringLiteral("episode_id"), episodeId},
        {QStringLiteral("assessment_type"), QStringLiteral("baseline")}
    };
    assert(!restarted.create(QStringLiteral("rehabilitation-assessments"), emptyAssessment,
                             rejectedAssessment, &error));
    assert(error == QStringLiteral("REHABILITATION_ASSESSMENT_VALUE_REQUIRED"));
    QJsonObject fractionalStrength = assessmentPayload;
    fractionalStrength.insert(QStringLiteral("strength_mrc"), 3.5);
    assert(!restarted.create(QStringLiteral("rehabilitation-assessments"), fractionalStrength,
                             rejectedAssessment, &error));
    assert(error == QStringLiteral("REHABILITATION_ASSESSMENT_VALUE_OUT_OF_RANGE"));

    QJsonObject goalPayload{
        {QStringLiteral("patient_id"), id},
        {QStringLiteral("episode_id"), episodeId},
        {QStringLiteral("title"), QStringLiteral("Poprawa zgięcia kolana")},
        {QStringLiteral("metric_id"), QStringLiteral("knee_flexion_rom")},
        {QStringLiteral("baseline_value"), 75.0},
        {QStringLiteral("target_value"), 120.0},
        {QStringLiteral("unit"), QStringLiteral("degrees")},
        {QStringLiteral("target_date"), QStringLiteral("2026-12-01")}
    };
    QJsonObject goal;
    assert(restarted.create(QStringLiteral("rehabilitation-goals"), goalPayload, goal, &error));
    assert(goal.value(QStringLiteral("baseline_value")).toDouble() == 75.0);
    QJsonObject invalidGoal = goalPayload;
    invalidGoal.insert(QStringLiteral("target_date"), QStringLiteral("2026-02-30"));
    QJsonObject rejectedGoal;
    assert(!restarted.create(QStringLiteral("rehabilitation-goals"), invalidGoal, rejectedGoal, &error));
    assert(error == QStringLiteral("INVALID_REHABILITATION_GOAL_DATE"));
    invalidGoal = goalPayload;
    invalidGoal.remove(QStringLiteral("title"));
    assert(!restarted.create(QStringLiteral("rehabilitation-goals"), invalidGoal, rejectedGoal, &error));
    assert(error == QStringLiteral("INVALID_REHABILITATION_GOAL"));

    QJsonObject rehabSessionPayload{
        {QStringLiteral("patient_id"), id},
        {QStringLiteral("episode_id"), episodeId},
        {QStringLiteral("session_type"), QStringLiteral("treatment")},
        {QStringLiteral("session_status"), QStringLiteral("active")},
        {QStringLiteral("pre_session_pain_nrs"), 0}
    };
    QJsonObject rehabSession;
    assert(restarted.create(QStringLiteral("rehabilitation-sessions"), rehabSessionPayload,
                            rehabSession, &error));
    const QString rehabSessionId = rehabSession.value(QStringLiteral("id")).toString();
    assert(rehabSession.value(QStringLiteral("pre_session_pain_nrs")).toInt(-1) == 0);
    rehabSessionPayload.insert(QStringLiteral("post_session_pain_nrs"), 3);
    rehabSessionPayload.insert(QStringLiteral("session_status"), QStringLiteral("awaiting_24h"));
    QJsonObject updatedRehabSession;
    assert(restarted.update(QStringLiteral("rehabilitation-sessions"), rehabSessionId,
                            rehabSession.value(QStringLiteral("version")).toInt(),
                            rehabSessionPayload, updatedRehabSession, &error));
    assert(updatedRehabSession.value(QStringLiteral("post_session_pain_nrs")).toInt(-1) == 3);
    updatedRehabSession.insert(QStringLiteral("pain_at_24h_nrs"), 2);
    updatedRehabSession.insert(QStringLiteral("session_status"), QStringLiteral("completed"));
    QJsonObject completedRehabSession;
    assert(restarted.update(QStringLiteral("rehabilitation-sessions"), rehabSessionId,
                            updatedRehabSession.value(QStringLiteral("version")).toInt(),
                            updatedRehabSession, completedRehabSession, &error));
    assert(completedRehabSession.value(QStringLiteral("pain_at_24h_nrs")).toInt(-1) == 2);
    QJsonObject invalidPainSession = completedRehabSession;
    invalidPainSession.insert(QStringLiteral("pain_at_24h_nrs"), 11);
    QJsonObject rejectedSession;
    assert(!restarted.update(QStringLiteral("rehabilitation-sessions"), rehabSessionId,
                             completedRehabSession.value(QStringLiteral("version")).toInt(),
                             invalidPainSession, rejectedSession, &error));
    assert(error == QStringLiteral("INVALID_REHABILITATION_SESSION_PAIN_NRS"));

    QJsonObject observationPayload{
        {QStringLiteral("patient_id"), id},
        {QStringLiteral("episode_id"), episodeId},
        {QStringLiteral("session_id"), rehabSessionId},
        {QStringLiteral("exercise_name"), QStringLiteral("Zgięcie kolana w odciążeniu")},
        {QStringLiteral("completed_sets"), 3},
        {QStringLiteral("completed_repetitions"), 10},
        {QStringLiteral("pain_before"), 4},
        {QStringLiteral("pain_after"), 2},
        {QStringLiteral("movement_quality"), QStringLiteral("acceptable")}
    };
    QJsonObject observation;
    assert(restarted.create(QStringLiteral("rehabilitation-observations"), observationPayload,
                            observation, &error));
    QJsonObject invalidObservation = observationPayload;
    invalidObservation.insert(QStringLiteral("pain_after"), 11);
    QJsonObject rejectedObservation;
    assert(!restarted.create(QStringLiteral("rehabilitation-observations"), invalidObservation,
                             rejectedObservation, &error));
    assert(error == QStringLiteral("REHABILITATION_OBSERVATION_VALUE_OUT_OF_RANGE"));
    invalidObservation = observationPayload;
    invalidObservation.insert(QStringLiteral("completed_sets"), 1.5);
    assert(!restarted.create(QStringLiteral("rehabilitation-observations"), invalidObservation,
                             rejectedObservation, &error));
    assert(error == QStringLiteral("INVALID_REHABILITATION_OBSERVATION_VALUE"));

    QJsonObject decisionPayload{
        {QStringLiteral("patient_id"), id},
        {QStringLiteral("episode_id"), episodeId},
        {QStringLiteral("session_id"), rehabSessionId},
        {QStringLiteral("decision"), QStringLiteral("HOLD")},
        {QStringLiteral("clinician_approval_required"), true}
    };
    QJsonObject decision;
    assert(restarted.create(QStringLiteral("rehabilitation-decisions"), decisionPayload,
                            decision, &error));

    QJsonObject invalidEpisodeContext{
        {QStringLiteral("patient_id"), QStringLiteral("00000000-0000-4000-8000-000000000002")},
        {QStringLiteral("episode_id"), episodeId}
    };
    QJsonObject rejectedContext;
    assert(!restarted.create(QStringLiteral("rehabilitation-assessments"), invalidEpisodeContext,
                             rejectedContext, &error));
    assert(error == QStringLiteral("PATIENT_NOT_FOUND"));

    assert(!restarted.remove(QStringLiteral("rehabilitation-episodes"), episodeId, 1, &error));
    assert(error == QStringLiteral("REHABILITATION_EPISODE_HAS_REFERENCES"));
    assert(!restarted.remove(QStringLiteral("rehabilitation-sessions"), rehabSessionId,
                            completedRehabSession.value(QStringLiteral("version")).toInt(), &error));
    assert(error == QStringLiteral("REHABILITATION_SESSION_HAS_REFERENCES"));

    assert(restarted.remove(QStringLiteral("rehabilitation-decisions"),
                            decision.value(QStringLiteral("id")).toString(), 1, &error));
    assert(restarted.remove(QStringLiteral("rehabilitation-observations"),
                            observation.value(QStringLiteral("id")).toString(), 1, &error));
    assert(restarted.remove(QStringLiteral("rehabilitation-sessions"), rehabSessionId,
                            completedRehabSession.value(QStringLiteral("version")).toInt(), &error));
    assert(restarted.remove(QStringLiteral("rehabilitation-goals"),
                            goal.value(QStringLiteral("id")).toString(), 1, &error));
    assert(restarted.remove(QStringLiteral("rehabilitation-assessments"),
                            historicalLinkedAssessment.value(QStringLiteral("id")).toString(), 1, &error));
    assert(restarted.remove(QStringLiteral("rehabilitation-assessments"),
                            assessment.value(QStringLiteral("id")).toString(), 1, &error));
    assert(restarted.remove(QStringLiteral("rehabilitation-episodes"), episodeId, 1, &error));

    assert(restarted.remove(QStringLiteral("patients"), id,
                             collisionUpdate.value(QStringLiteral("version")).toInt(), &error));
    assert(!restarted.get(QStringLiteral("patients"), id, loaded, &error));
    assert(error == QStringLiteral("RESOURCE_NOT_FOUND"));

    // BF-160: independent instances must share the same write transaction lock.
    {
        const QString lockRoot = directory.filePath(QStringLiteral("lock-store"));
        biofeedback::data::JsonResourceRepository a(lockRoot), b(lockRoot);
        QJsonObject item, changed;
        assert(a.create(QStringLiteral("patients"),patientPayload,item,&error));
        const QString itemId=item.value(QStringLiteral("id")).toString();
        QLockFile lock(QDir(lockRoot).filePath(QStringLiteral(".resource-write.lock")));
        assert(lock.tryLock(0));
        assert(!b.update(QStringLiteral("patients"),itemId,1,patientPayload,changed,&error));
        assert(error==QStringLiteral("STORAGE_BUSY"));
        lock.unlock();
        assert(b.update(QStringLiteral("patients"),itemId,1,patientPayload,changed,&error));
        assert(!a.update(QStringLiteral("patients"),itemId,1,patientPayload,changed,&error));
        assert(error==QStringLiteral("VERSION_CONFLICT"));
    }

    // BF-161: a saturated record version cannot wrap or overwrite the record.
    {
        const QString versionRoot=directory.filePath(QStringLiteral("version-store"));
        biofeedback::data::JsonResourceRepository versionRepo(versionRoot);
        QJsonObject item, changed;
        assert(versionRepo.create(QStringLiteral("patients"),patientPayload,item,&error));
        const QString itemId=item.value(QStringLiteral("id")).toString();
        item.insert(QStringLiteral("version"),std::numeric_limits<int>::max());
        QFile file(QDir(versionRoot).filePath(QStringLiteral("patients/")+itemId+QStringLiteral(".json")));
        assert(file.open(QIODevice::WriteOnly|QIODevice::Truncate));
        const auto bytes=QJsonDocument(item).toJson(QJsonDocument::Compact);
        assert(file.write(bytes)==bytes.size());file.close();
        assert(!versionRepo.update(QStringLiteral("patients"),itemId,std::numeric_limits<int>::max(),patientPayload,changed,&error));
        assert(error==QStringLiteral("RESOURCE_VERSION_EXHAUSTED"));
        assert(versionRepo.get(QStringLiteral("patients"),itemId,changed,&error));
        assert(changed.value(QStringLiteral("version")).toInt()==std::numeric_limits<int>::max());
        for (const QJsonValue invalidVersion : {QJsonValue(1.5), QJsonValue("1"), QJsonValue(0),
                 QJsonValue(static_cast<double>(std::numeric_limits<int>::max())+1.0)}) {
            item.insert(QStringLiteral("version"),invalidVersion);
            assert(file.open(QIODevice::WriteOnly|QIODevice::Truncate));
            const auto invalidBytes=QJsonDocument(item).toJson(QJsonDocument::Compact);
            assert(file.write(invalidBytes)==invalidBytes.size());
            file.close();
            changed=QJsonObject{{"sentinel",true}};
            assert(!versionRepo.get(QStringLiteral("patients"),itemId,changed,&error));
            assert(error==QStringLiteral("RESOURCE_INTEGRITY_ERROR"));
            assert(changed==QJsonObject({{"sentinel",true}}));
            assert(!versionRepo.update(QStringLiteral("patients"),itemId,1,patientPayload,changed,&error));
            assert(error==QStringLiteral("RESOURCE_INTEGRITY_ERROR"));
        }
    }

    // Encrypted storage expands Base64: a valid 13 MiB plaintext record must remain readable.
    {
        biofeedback::data::JsonResourceRepository largeRepo(directory.filePath(QStringLiteral("large-encrypted")),key,true);
        QJsonObject largePayload{{QStringLiteral("blob"),QString(13*1024*1024,QLatin1Char('x'))}},stored,loaded;
        assert(largeRepo.create(QStringLiteral("measurements"),largePayload,stored,&error));
        assert(largeRepo.get(QStringLiteral("measurements"),stored.value(QStringLiteral("id")).toString(),loaded,&error));
        assert(loaded.value(QStringLiteral("blob")).toString().size()==13*1024*1024);
    }

    // BF-159: the legacy list must fail explicitly instead of returning a partial collection.
    {
        const QString listRoot=directory.filePath(QStringLiteral("list-limit"));
        biofeedback::data::JsonResourceRepository listRepo(listRoot);
        assert(QDir().mkpath(QDir(listRoot).filePath(QStringLiteral("measurements"))));
        const QString dataDir=QDir(listRoot).filePath(QStringLiteral("measurements"));
        for (int i=0;i<4097;++i) {
            QFile file(QDir(dataDir).filePath(QString::number(i)+QStringLiteral(".json")));
            assert(file.open(QIODevice::WriteOnly));
            file.close();
        }
        assert(listRepo.list(QStringLiteral("measurements"),&error).isEmpty());
        assert(error==QStringLiteral("RESOURCE_LIST_LIMIT_EXCEEDED"));
    }

    // BF-159: cursor traversal is deterministic and does not duplicate records.
    {
        biofeedback::data::JsonResourceRepository pageRepo(directory.filePath(QStringLiteral("page-store")));
        QStringList expected, actual;
        for(int i=0;i<5;++i){
            QJsonObject created;
            assert(pageRepo.create(QStringLiteral("measurements"),QJsonObject{{"sample_count",i+1}},created,&error));
            expected.append(created.value("id").toString());
        }
        expected.sort();
        QString cursor,next;
        do {
            const auto page=pageRepo.listPage(QStringLiteral("measurements"),cursor,2,next,&error);
            assert(error.isEmpty() && page.size()<=2);
            for(const auto item:page) actual.append(item.toObject().value("id").toString());
            cursor=next;
        } while(!cursor.isEmpty());
        assert(actual==expected);
        assert(pageRepo.listPage(QStringLiteral("measurements"),QString(),0,next,&error).isEmpty());
        assert(error==QStringLiteral("INVALID_RESOURCE_PAGE") && next.isEmpty());
    }

    // BF-247: normalized references must be stored consistently and protect
    // both new and pre-existing padded records from orphaning on deletion.
    const QString relationRoot = directory.filePath(QStringLiteral("relation-store"));
    biofeedback::data::JsonResourceRepository relations(relationRoot, QString(), false);
    QJsonObject relationPatient, relationMeasurement, relationUpdated, relationLoaded;
    if (!relations.create(QStringLiteral("patients"), patientPayload, relationPatient, &error))
        std::abort();
    const QString relationId = relationPatient.value(QStringLiteral("id")).toString();
    const QString paddedId = QStringLiteral("  ") + relationId + QStringLiteral("\t ");
    QJsonObject paddedMeasurement{{QStringLiteral("patient_id"), paddedId},
                                  {QStringLiteral("sample_count"), 1}};
    if (!relations.create(QStringLiteral("measurements"), paddedMeasurement, relationMeasurement, &error) ||
        relationMeasurement.value(QStringLiteral("patient_id")).toString() != relationId)
        std::abort();
    const QString relationMeasurementId = relationMeasurement.value(QStringLiteral("id")).toString();
    if (!relations.update(QStringLiteral("measurements"), relationMeasurementId, 1,
                          paddedMeasurement, relationUpdated, &error) ||
        relationUpdated.value(QStringLiteral("patient_id")).toString() != relationId ||
        !relations.get(QStringLiteral("measurements"), relationMeasurementId, relationLoaded, &error) ||
        relationLoaded.value(QStringLiteral("patient_id")).toString() != relationId)
        std::abort();

    if (relations.remove(QStringLiteral("patients"), relationId, 1, &error) ||
        error != QStringLiteral("PATIENT_HAS_REFERENCES")) std::abort();

    // Simulate an existing record created by a pre-fix version (synthetic data).
    relationLoaded.insert(QStringLiteral("patient_id"), paddedId);
    QFile legacyReference(QDir(relationRoot).filePath(
        QStringLiteral("measurements/") + relationMeasurementId + QStringLiteral(".json")));
    const QByteArray legacyBytes = QJsonDocument(relationLoaded).toJson(QJsonDocument::Compact);
    if (!legacyReference.open(QIODevice::WriteOnly | QIODevice::Truncate) ||
        legacyReference.write(legacyBytes) != legacyBytes.size()) std::abort();
    legacyReference.close();
    if (relations.remove(QStringLiteral("patients"), relationId, 1, &error) ||
        error != QStringLiteral("PATIENT_HAS_REFERENCES")) std::abort();
    if (!relations.remove(QStringLiteral("measurements"), relationMeasurementId, 2, &error) ||
        !relations.remove(QStringLiteral("patients"), relationId, 1, &error)) std::abort();

#ifndef Q_OS_WIN
    // BF-246: an unreadable dependent record must not disappear from
    // relationship scans. Synthetic data only. On privileged runners the
    // file may remain readable, but the operation must still be rejected.
    const QString scanRoot = directory.filePath(QStringLiteral("scan-store"));
    biofeedback::data::JsonResourceRepository scanRepo(scanRoot, QString(), false);
    QJsonObject scanPatient, scanMeasurement, duplicate;
    if (!scanRepo.create(QStringLiteral("patients"), patientPayload, scanPatient, &error))
        std::abort();
    const QString scanId = scanPatient.value(QStringLiteral("id")).toString();
    const QString scanPatientPath = QDir(scanRoot).filePath(
        QStringLiteral("patients/") + scanId + QStringLiteral(".json"));
    if (!QFile::setPermissions(scanPatientPath, QFileDevice::WriteOwner)) std::abort();
    const bool duplicateCreated = scanRepo.create(QStringLiteral("patients"), patientPayload,
                                                 duplicate, &error);
    const QString duplicateError = error;
    if (!QFile::setPermissions(scanPatientPath, QFileDevice::ReadOwner | QFileDevice::WriteOwner))
        std::abort();
    if (duplicateCreated || (duplicateError != QStringLiteral("RESOURCE_READ_FAILED") &&
                             duplicateError != QStringLiteral("DUPLICATE_PATIENT_REFERENCE")))
        std::abort();

    QJsonObject scanPayload{{QStringLiteral("patient_id"), scanId},
                            {QStringLiteral("sample_count"), 1}};
    if (!scanRepo.create(QStringLiteral("measurements"), scanPayload, scanMeasurement, &error))
        std::abort();
    const QString scanMeasurementId = scanMeasurement.value(QStringLiteral("id")).toString();
    const QString scanMeasurementPath = QDir(scanRoot).filePath(
        QStringLiteral("measurements/") + scanMeasurementId + QStringLiteral(".json"));
    if (!QFile::setPermissions(scanMeasurementPath, QFileDevice::WriteOwner)) std::abort();
    const bool patientRemoved = scanRepo.remove(QStringLiteral("patients"), scanId, 1, &error);
    const QString deletionError = error;
    if (!QFile::setPermissions(scanMeasurementPath, QFileDevice::ReadOwner | QFileDevice::WriteOwner))
        std::abort();
    if (patientRemoved || (deletionError != QStringLiteral("RESOURCE_READ_FAILED") &&
                           deletionError != QStringLiteral("PATIENT_HAS_REFERENCES")))
        std::abort();
    if (!scanRepo.remove(QStringLiteral("measurements"), scanMeasurementId, 1, &error) ||
        !scanRepo.remove(QStringLiteral("patients"), scanId, 1, &error)) std::abort();
#endif

    biofeedback::data::JsonResourceRepository missingKey(root, QString(), true);
    assert(!missingKey.isReady());
    assert(missingKey.initializationError() == QStringLiteral("ENCRYPTION_KEY_REQUIRED"));

    std::cout << "json_resource_repository_regression: PASS\n";
    return 0;
}
