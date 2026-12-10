#include "data/DataManager.hpp"

#include <cstdio>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
#include <fstream>
#include <sys/stat.h>
#include <unistd.h>

namespace {

const char* kExercisesFile = "/tmp/biofeedback_dm_exercises.json";
const char* kResultsFile = "/tmp/biofeedback_dm_results.json";
const char* kPatientFile = "/tmp/biofeedback_dm_patient.json";
const char* kAtomicFailureDirectory = "/tmp/biofeedback_dm_atomic_failure_dir";
const char* kAtomicFailureFile = "/tmp/biofeedback_dm_atomic_failure_dir/target.dat";

void expect(bool condition, const std::string& message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

} // namespace

int main() {
    try {
        DataManager noKey; // Default development mode: plaintext files, no key required.
        PatientData developmentPatient; developmentPatient.id = "development";
        expect(noKey.savePatientData(developmentPatient, kPatientFile, false), "plaintext development-mode patient write");
        expect(noKey.loadPatientData(kPatientFile, false).id == "development", "plaintext development-mode patient read");

        // BF-232: a failed request to enable encryption must not downgrade
        // subsequent storage to plaintext, even if a caller ignores the result.
        const auto readBytes = [](const std::string& path) {
            std::ifstream input(path, std::ios::binary);
            return std::string(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>());
        };
        const std::string before = readBytes(kPatientFile);
        expect(PatientData::fromJson(R"({"nested":{"id":"not-root"}})").id.empty(),"nested id is not a patient id");
        expect(PatientData::fromJson(R"({"id":7,"firstName":"synthetic"})").id.empty(),"wrong patient id type");
        expect(PatientData::fromJson(R"({"id":"synthetic","firstName":7})").id.empty(),"wrong field type");
        expect(PatientData::fromJson(R"({"id":"synthetic")").id.empty(),"truncated JSON");
        const auto unicode=PatientData::fromJson(R"({"id":"synthetic","firstName":"\u0141","medicalHistory":"a\u0001b"})");
        expect(unicode.firstName=="Ł" && unicode.medicalHistory==std::string("a\x01" "b",3),"Unicode and control escape round-trip");
        expect(!noKey.savePatientData(PatientData{},kPatientFile,false),"empty patient id must reject write");
        expect(readBytes(kPatientFile)==before,"rejected patient write preserves existing record");
        {
            using Status=DataManager::PatientReadStatus;
            PatientData checked; checked.id="sentinel";
            expect(noKey.readPatientData(kPatientFile,checked)==Status::Ok && checked.id=="development","checked patient read");
            const std::string badPath=std::string(kPatientFile)+".invalid";
            std::remove(badPath.c_str());
            expect(noKey.readPatientData(badPath,checked)==Status::NotFound,"missing checked record");
            { std::ofstream out(badPath); out << "{invalid"; }
            expect(noKey.readPatientData(badPath,checked)==Status::InvalidRecord,"malformed checked record");
            { std::ofstream out(badPath); out << "BFENC:v1:invalid"; }
            expect(noKey.readPatientData(badPath,checked)==Status::DecryptionFailed,"invalid encrypted checked record");
            expect(checked.id=="development","failed checked read preserves output");
            std::remove(badPath.c_str());
        }
        expect(!noKey.setEncryptionEnabled(true), "enable must report a missing encryption key");
        expect(noKey.isEncryptionEnabled(), "requested encryption policy must remain active");
        expect(!noKey.savePatientData(developmentPatient, kPatientFile, false),
               "failed enable must block patient writes");
        expect(!noKey.saveExercises({}, kPatientFile, false), "failed enable must block exercise writes");
        expect(!noKey.saveExerciseResults({}, kPatientFile, false), "failed enable must block result writes");
        expect(!noKey.saveTrainingPlan(TrainingPlan{}, kPatientFile, false), "failed enable must block plan writes");
        expect(!noKey.exportToJson("should-not-write", kPatientFile), "failed enable must block export");
        expect(readBytes(kPatientFile) == before, "failed policy must preserve previous bytes");
        expect(noKey.setEncryptionEnabled(false), "explicit disable must succeed");
        expect(noKey.savePatientData(developmentPatient, kPatientFile, false),
               "explicit development mode remains available");

        DataManager invalidated;
        invalidated.setEncryptionKey("synthetic-regression-key-material-only");
        invalidated.clearEncryptionKey();
        expect(invalidated.isEncryptionEnabled(), "clearing key must retain policy");
        expect(!invalidated.savePatientData(developmentPatient, kPatientFile, false),
               "clearing an active key must not downgrade encryption policy");
        invalidated.setEncryptionKey("short");
        expect(invalidated.isEncryptionEnabled(), "invalid replacement must retain policy");
        expect(!invalidated.exportToJson("should-not-write", kPatientFile),
               "invalid replacement key must not downgrade encryption policy");
        expect(readBytes(kPatientFile) == before, "invalidated key must preserve previous bytes");

        DataManager dm;
        dm.setEncryptionKey("regression-key-material-32-bytes");

        // BF-RPI-C13: direct typed exercise and plan JSON round-trip.
        Exercise fixture{};
        fixture.id = "synthetic-exercise-a";
        fixture.name = "Ćwiczenie \"A\"";
        fixture.description = "Zażółć gęślą\nNowa linia";
        fixture.category = "synthetic";
        fixture.sets = 3;
        fixture.reps = 7;
        fixture.weight = 2.5;
        fixture.notes = "Ścieżka\\test";
        const auto verifyExercise = [&](const Exercise& actual, const Exercise& expected) {
            expect(actual.id == expected.id && actual.name == expected.name &&
                   actual.description == expected.description && actual.category == expected.category &&
                   actual.notes == expected.notes, "exercise text round-trip");
            expect(actual.sets == expected.sets && actual.reps == expected.reps &&
                   actual.weight == expected.weight, "exercise numeric round-trip");
        };
        verifyExercise(Exercise::fromJson(fixture.toJson()), fixture);
        auto secondFixture = fixture;
        secondFixture.id = "synthetic-exercise-b";
        secondFixture.reps = 11;
        TrainingPlan fixturePlan{};
        fixturePlan.id = "synthetic-plan";
        fixturePlan.name = "Plan \"Ł\"";
        fixturePlan.description = "Próba\nOpis";
        fixturePlan.exercises = {secondFixture, fixture};
        const auto decodedPlan = TrainingPlan::fromJson(fixturePlan.toJson());
        expect(decodedPlan.id == fixturePlan.id && decodedPlan.name == fixturePlan.name &&
               decodedPlan.description == fixturePlan.description && decodedPlan.exercises.size() == 2,
               "training plan metadata round-trip");
        verifyExercise(decodedPlan.exercises[0], secondFixture);
        verifyExercise(decodedPlan.exercises[1], fixture);
        expect(Exercise::fromJson(R"({"id":"synthetic","sets":"3"})").id.empty(), "text sets rejected");
        expect(Exercise::fromJson(R"({"id":"synthetic","reps":true})").id.empty(), "boolean reps rejected");
        expect(Exercise::fromJson(R"({"id":"synthetic","weight":"2.5"})").id.empty(), "text weight rejected");

        std::vector<Exercise> exercises;
        Exercise ex1;
        ex1.id = "ex-1";
        ex1.name = "Bracing \"A\"";
        ex1.description = "Stabilizacja\\Core";
        ex1.category = "core";
        ex1.sets = 3;
        ex1.reps = 10;
        ex1.weight = 0.0;
        ex1.notes = "uwaga: token-with-}-inside";

        Exercise ex2;
        ex2.id = "ex-2";
        ex2.name = "Glute bridge";
        ex2.description = "Mostek biodrowy";
        ex2.category = "rehab";
        ex2.sets = 4;
        ex2.reps = 12;
        ex2.weight = 5.5;
        ex2.notes = "progresja";

        exercises.push_back(ex1);
        exercises.push_back(ex2);

        expect(dm.saveExercises(exercises, kExercisesFile, false), "saveExercises powinno się udać");

        // BF-233: a caller's legacy flag must not bypass required encryption.
        expect(readBytes(kExercisesFile).rfind("BFENC:v1:", 0) == 0,
               "exercise catalog must follow the configured encryption policy");
        expect(readBytes(kExercisesFile).find("token-with-}-inside") == std::string::npos,
               "exercise notes must not be stored in plaintext");
        expect(dm.loadExercises(kExercisesFile, true).size() == 2,
               "legacy true flag remains compatible");
        dm.setEncryptionEnabled(false);
        expect(dm.loadExercises(kExercisesFile, false).size() == 2,
               "encrypted catalog remains readable after explicit policy disable");
        expect(dm.saveExercises(exercises, kExercisesFile, false),
               "explicit plaintext development mode catalog write");
        expect(readBytes(kExercisesFile).rfind("BFENC:v1:", 0) != 0,
               "plaintext catalog allowed in explicit development mode");
        expect(dm.setEncryptionEnabled(true), "restore required encryption");
        expect(dm.loadExercises(kExercisesFile, false).empty(),
               "reject plaintext catalog under required encryption");
        expect(dm.saveExercises(exercises, kExercisesFile, false),
               "required encryption catalog rewrite");

        const auto loadedExercises = dm.loadExercises(kExercisesFile, false);
        expect(loadedExercises.size() == 2, "loadExercises powinno zwrócić 2 elementy");
        expect(loadedExercises[0].id == "ex-1", "exercise[0].id");
        expect(loadedExercises[0].name == "Bracing \"A\"", "exercise[0].name z escapowaniem");
        expect(loadedExercises[1].name == "Glute bridge", "exercise[1].name");
        expect(Exercise::fromJson(R"({"id":"synthetic","sets":1.5})").id.empty(),"fractional exercise count rejected");
        const auto exerciseBytes=readBytes(kExercisesFile);
        auto invalidExercises=exercises;
        invalidExercises.back().id.clear();invalidExercises.back().name.clear();
        expect(!dm.saveExercises(invalidExercises,kExercisesFile,false),"invalid catalog write rejected");
        expect(readBytes(kExercisesFile)==exerciseBytes,"invalid catalog preserves previous bytes");
        expect(dm.exportToJson("["+exercises.front().toJson()+",17]",kExercisesFile),"synthetic malformed catalog");
        expect(dm.loadExercises(kExercisesFile,false).empty(),"malformed catalog must not return subset");
        expect(dm.saveExercises(exercises,kExercisesFile,false),"restore synthetic catalog");

        std::vector<ExerciseResult> results;
        ExerciseResult r1;
        r1.id = "r-1";
        r1.patientId = "p-1";
        r1.exerciseId = "ex-1";
        r1.date = "2026-04-16";
        r1.completedSets = 3;
        r1.completedReps = 10;
        r1.actualWeight = 0.0;
        r1.rating = "łatwe";
        r1.notes = "ok";

        ExerciseResult r2;
        r2.id = "r-2";
        r2.patientId = "p-2";
        r2.exerciseId = "ex-2";
        r2.date = "2026-04-16";
        r2.completedSets = 4;
        r2.completedReps = 12;
        r2.actualWeight = 5.5;
        r2.rating = "średnie";
        r2.notes = "postęp";

        results.push_back(r1);
        results.push_back(r2);

        expect(dm.saveExerciseResults(results, kResultsFile, false), "saveExerciseResults powinno się udać");

        const auto loadedResults = dm.loadExerciseResults(kResultsFile, false);
        expect(loadedResults.size() == 2, "loadExerciseResults powinno zwrócić 2 elementy");
        expect(loadedResults[0].patientId == "p-1", "result[0].patientId");
        expect(loadedResults[1].exerciseId == "ex-2", "result[1].exerciseId");
        const auto resultBytes=readBytes(kResultsFile);
        auto incomplete=results;
        incomplete.back().patientId.clear();
        expect(!dm.saveExerciseResults(incomplete,kResultsFile,false),"incomplete linked result must reject write");
        expect(readBytes(kResultsFile)==resultBytes,"failed result write preserves existing archive");
        expect(dm.exportToJson("["+results.front().toJson()+",{\"id\":\"incomplete\"}]",kResultsFile),"synthetic malformed archive fixture");
        expect(dm.loadExerciseResults(kResultsFile,false).empty(),"malformed archive must not return a misleading subset");
        expect(dm.saveExerciseResults(results,kResultsFile,false),"restore synthetic results fixture");

        PatientData patient;
        patient.id = "p-1";
        patient.firstName = "Jan \"J\"";
        patient.lastName = "Kowalski";
        patient.pesel = "90010112345";
        patient.birthDate = "1990-01-01";
        patient.gender = "M";
        patient.phoneNumber = "+48 123 456 789";
        patient.email = "jan@example.com";
        patient.address = "ul. Testowa 1\\2";
        patient.medicalHistory = "Ból kolana\npo urazie";

        expect(dm.savePatientData(patient, kPatientFile, false), "savePatientData powinno się udać");
        const auto loadedPatient = dm.loadPatientData(kPatientFile, false);
        expect(loadedPatient.firstName == patient.firstName, "patient.firstName z escapowaniem");
        expect(loadedPatient.address == patient.address, "patient.address z backslash");
        expect(loadedPatient.medicalHistory == patient.medicalHistory, "patient.medicalHistory z newline");

        TrainingPlan plan;
        plan.id = "plan-1";
        plan.patientId = "p-1";
        plan.name = "Rehabilitation plan";
        plan.description = "Encrypted plan";
        plan.exercises=exercises;
        expect(dm.saveTrainingPlan(plan, kResultsFile, false), "szyfrowany plan treningowy");
        const auto loadedPlan = dm.loadTrainingPlan(kResultsFile, false);
        expect(loadedPlan.id == plan.id && loadedPlan.patientId == plan.patientId, "odszyfrowany plan treningowy");
        expect(loadedPlan.exercises.size()==2 && loadedPlan.exercises[0].notes==exercises[0].notes &&
               loadedPlan.exercises[1].weight==exercises[1].weight,"restore nested exercise array");
        const auto planBytes=readBytes(kResultsFile);
        auto invalidPlan=plan;
        invalidPlan.exercises.back().sets=-1;
        expect(!dm.saveTrainingPlan(invalidPlan,kResultsFile,false),"invalid nested exercise rejects plan write");
        expect(readBytes(kResultsFile)==planBytes,"invalid plan preserves previous bytes");
        expect(TrainingPlan::fromJson(R"({"id":"legacy-plan"})").id=="legacy-plan","legacy plan without array remains readable");
        expect(TrainingPlan::fromJson(R"({"id":"broken","exercises":[7]})").id.empty(),"invalid nested array rejects plan");

        const std::string exportPayload = "protected-json-payload";
        expect(dm.exportToJson(exportPayload, kResultsFile), "szyfrowany eksport JSON");
        expect(dm.importFromJson(kResultsFile) == exportPayload, "odszyfrowany import JSON");

        // Turning encryption off must not make existing BFENC files unreadable.
        // The existing encrypted patient record remains readable with the same key.
        dm.setEncryptionEnabled(false);
        expect(dm.loadPatientData(kPatientFile, false).firstName == patient.firstName,
               "encrypted patient data remains readable after disabling encryption");

        // Explicitly switch the same manager to plaintext development mode.
        patient.id = "p-plaintext";
        expect(dm.savePatientData(patient, kPatientFile, false), "plaintext mode patient save");
        std::ifstream plainPatientFile(kPatientFile, std::ios::binary);
        std::string plainPatient((std::istreambuf_iterator<char>(plainPatientFile)), std::istreambuf_iterator<char>());
        expect(plainPatient.find("BFENC:v1:") != 0, "patient file must be plaintext when encryption is disabled");
        expect(dm.loadPatientData(kPatientFile, false).id == "p-plaintext", "plaintext mode patient read");

        expect(dm.saveExerciseResults(results, kResultsFile, false), "plaintext mode exercise results save");
        expect(dm.loadExerciseResults(kResultsFile, false).size() == 2, "plaintext mode exercise results read");
        expect(dm.saveTrainingPlan(plan, kResultsFile, false), "plaintext mode training plan save");
        expect(dm.loadTrainingPlan(kResultsFile, false).id == plan.id, "plaintext mode training plan read");
        expect(dm.exportToJson(exportPayload, kResultsFile), "plaintext mode JSON export");
        expect(dm.importFromJson(kResultsFile) == exportPayload, "plaintext mode JSON import");


        // /proc/self/cmdline is a read-only, stable process attribute. Using it
        // avoids chmod semantics under root and avoids volatile status counters.
        // The previous contents of the existing destination must remain intact.
        const std::string protectedDestination = "/proc/self/cmdline";
        std::ifstream protectedBeforeFile(protectedDestination, std::ios::binary);
        const std::string protectedBefore(
            (std::istreambuf_iterator<char>(protectedBeforeFile)),
            std::istreambuf_iterator<char>());
        expect(!protectedBefore.empty(), "read stable protected destination before failed atomic write");
        const bool interruptedWrite = dm.exportToJson(
            "payload-that-cannot-be-written", protectedDestination);
        expect(!interruptedWrite, "read-only proc destination must reject atomic write");
        std::ifstream protectedAfterFile(protectedDestination, std::ios::binary);
        const std::string protectedAfter(
            (std::istreambuf_iterator<char>(protectedAfterFile)),
            std::istreambuf_iterator<char>());
        expect(protectedAfter == protectedBefore,
               "read-only proc destination must remain unchanged after failed atomic write");

        std::remove(kAtomicFailureFile);
        ::rmdir(kAtomicFailureDirectory);
        std::remove(kExercisesFile);
        std::remove(kResultsFile);
        std::remove(kPatientFile);
        std::cout << "OK: data_manager_regression" << std::endl;
        return 0;
    } catch (const std::exception& ex) {
        std::remove(kAtomicFailureFile);
        ::chmod(kAtomicFailureDirectory, 0700);
        ::rmdir(kAtomicFailureDirectory);
        std::remove(kExercisesFile);
        std::remove(kResultsFile);
        std::remove(kPatientFile);
        std::cerr << "FAIL: " << ex.what() << std::endl;
        return 1;
    }
}
