#include "tui/TuiModel.hpp"
#include "tui/RestCountdown.hpp"
#include "tui/LiveForcePresentation.hpp"
#include "tui/SingleLineText.hpp"
#include "core/Version.hpp"
#include "tui/MeasurementArchiveBuffer.hpp"
#include "sensor/SerialCommunication.hpp"
#include "sensor/MeasurementSerialAdapter.hpp"
#include "measurement/MeasurementEngine.hpp"
#include "training/RepetitionDetector.hpp"
#include "core/DebugManager.hpp"
#include "core/RuntimePaths.hpp"
#include "core/Authentication.hpp"
#include "api/HttpApiClient.hpp"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileDevice>
#include <QTextStream>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QUrl>
#include <QUuid>
#include <QStringList>

#include <ncurses.h>

#include <algorithm>
#include <clocale>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <unistd.h>
#include <iomanip>
#include <iostream>
#include <memory>
#include <mutex>
#include <sstream>
#include <string>
#include <vector>
#include <cmath>

namespace {
constexpr int kMinimumColumns = 72;
constexpr int kMinimumRows = 25; // training status must fit above the footer

std::unique_ptr<biofeedback::api::HttpApiClient> authenticateTuiUser() {
    const QString usersPath = biofeedback::runtime::ensureUserConfigFile(QStringLiteral("users.json"));
    if (usersPath.isEmpty()) {
        std::cerr << "Nie można przygotować magazynu kont.\n";
        return {};
    }

    auto authentication = std::make_unique<biofeedback::Authentication>(usersPath.toStdString());
    const QString configPath = biofeedback::runtime::ensureUserConfigFile(QStringLiteral("config.json"));
    QFile configFile(configPath);
    bool encryptionEnabled = false;
    const QString encryptionKey = QString::fromUtf8(qgetenv("BIOFEEDBACK_ENCRYPTION_KEY"));
    if (!configPath.isEmpty() && configFile.open(QIODevice::ReadOnly)) {
        QJsonParseError parseError;
        const QJsonDocument document = QJsonDocument::fromJson(configFile.readAll(), &parseError);
        if (parseError.error == QJsonParseError::NoError && document.isObject())
            encryptionEnabled = document.object().value(QStringLiteral("encryption"))
                .toObject().value(QStringLiteral("enabled")).toBool(false);
    }
    if (encryptionEnabled && encryptionKey.toUtf8().size() < 32) {
        std::cerr << "Szyfrowanie kont jest włączone, ale brakuje BIOFEEDBACK_ENCRYPTION_KEY.\n";
        return {};
    }
    authentication->setFileEncryption(encryptionEnabled, encryptionKey.toStdString());
    if (!authentication->loadUsers()) {
        std::cerr << "Nie można odczytać magazynu kont.\n";
        return {};
    }

    if (!authentication->hasUsers()) {
        std::cout << "Pierwsze uruchomienie TUI — utworzenie administratora.\n";
        std::string username;
        std::cout << "Nazwa administratora: ";
        if (!std::getline(std::cin, username) || username.empty()) return {};
        char* first = getpass("Nowe hasło (minimum 12 znaków): ");
        if (!first) return {};
        std::string password(first);
        std::memset(first, 0, std::strlen(first));
        char* second = getpass("Powtórz hasło: ");
        if (!second) {
            std::fill(password.begin(), password.end(), '\0');
            return {};
        }
        const bool matches = password == second;
        std::memset(second, 0, std::strlen(second));
        if (!matches || !authentication->createInitialAdministrator(username, password)) {
            std::fill(password.begin(), password.end(), '\0');
            std::cerr << "Nie udało się utworzyć administratora.\n";
            return {};
        }
        std::fill(password.begin(), password.end(), '\0');
        std::cout << "Konto administratora utworzone.\n";
    }

    std::string username;
    std::cout << "Użytkownik: ";
    if (!std::getline(std::cin, username) || username.empty()) return {};
    char* input = getpass("Hasło: ");
    if (!input) return {};
    std::string password(input);
    std::memset(input, 0, std::strlen(input));

    const bool loggedIn = authentication->login(username, password);
    if (!loggedIn || authentication->requiresPasswordChange()) {
        std::fill(password.begin(), password.end(), '\0');
        authentication->logout();
        std::cerr << "Logowanie nie powiodło się lub wymagane jest ustawienie nowego hasła.\n";
        return {};
    }

    QString apiUrl = QString::fromUtf8(qgetenv("BIOFEEDBACK_API_URL")).trimmed();
    if (apiUrl.isEmpty()) apiUrl = QStringLiteral("http://127.0.0.1:8765");
    std::unique_ptr<biofeedback::api::HttpApiClient> apiClient;
    try {
        apiClient = std::make_unique<biofeedback::api::HttpApiClient>(QUrl(apiUrl));
    } catch (const std::exception& error) {
        std::fill(password.begin(), password.end(), '\0');
        authentication->logout();
        std::cerr << "Niepoprawny adres serwera API: " << error.what() << "\n";
        return {};
    }
    QString apiError;
    const bool apiLogin = apiClient->login(
        QString::fromStdString(username), QString::fromStdString(password), &apiError);
    std::fill(password.begin(), password.end(), '\0');
    authentication->logout();
    if (!apiLogin) {
        std::cerr << "Nie można zalogować do wspólnego serwera danych: "
                  << apiError.toStdString() << "\n";
        return {};
    }
    std::cout << "Zalogowano do wspólnego serwera danych.\n";
    return apiClient;
}

struct LiveData {
    mutable std::mutex mutex;
    biofeedback::measurement::MeasurementSample latest;
    bool hasSample = false;
    std::vector<double> recentForceN;
    bool trainingActive = false;
    bool trainingPaused = false;
    double trainingTargetForceN = 50.0;
    int targetSeriesCount = 3;
    int targetRepsPerSeries = 8;
    int completedSeries = 0;
    int completedReps = 0;
    std::string trainingMessage = "Polacz czujnik, aby rozpoczac trening.";
    std::string exerciseName = "Uscisk dloni";
    int exercisePresetIndex = 0;
    struct SessionRep { int seriesIndex; int repetitionIndex; biofeedback::training::RepetitionRecord measurement; };
    std::vector<biofeedback::training::RepetitionRecord> currentSeries;
    std::vector<SessionRep> sessionRepetitions;
    biofeedback::training::SeriesSummary lastSeries;
    biofeedback::training::RepetitionDetector repetitionDetector;
    int restSeconds = 60;
    tui::RestCountdown restCountdown;
    bool trainingResting = false;
    bool sessionNeedsSave = false;
    bool sessionSaved = false;
    bool sessionSaveAttempted = false;
    bool sessionReplayUnsafe = false;
    QString sessionStartedAt;
    QString sessionFinishedAt;
    QString sessionRequestId;
    QString sessionResultRequestId;
    QString sessionServerId;
    QString sessionPatientId;
    QString measurementStartedAt;
    QString measurementPatientId;
    QString selectedPatientId;
    QJsonArray measurementSamples;
    bool measurementSaveInProgress = false;
    bool measurementReplayUnsafe = false;
    QJsonObject pendingMeasurementPayload;
    quint64 measurementDroppedCount = 0;
    std::string measurementMessage;
    std::uint64_t validSampleCount = 0;
    std::uint64_t invalidSampleCount = 0;
    QString lastSampleQuality = "brak probki";
    double lastPeakForceN = 0.0;
    double lastMeanForceN = 0.0;
    std::uint32_t lastRepDurationMs = 0;
    std::uint32_t lastTimeToPeakMs = 0;
};

// Call under live.mutex, only when selection is unlocked and archives are confirmed.
void clearPatientPresentation(LiveData& live) {
    live.hasSample = false;
    live.latest = {};
    live.recentForceN.clear();
    live.lastSampleQuality = QStringLiteral("brak probki");
    live.lastPeakForceN = 0.0;
    live.lastMeanForceN = 0.0;
    live.lastRepDurationMs = 0;
    live.lastTimeToPeakMs = 0;
    live.lastSeries = {};
    live.currentSeries.clear();
    live.sessionRepetitions.clear();
    live.completedSeries = 0;
    live.completedReps = 0;
    live.trainingMessage = "Polacz czujnik, aby rozpoczac trening.";
    live.measurementMessage.clear();
}

// The operator stops training before disconnecting the only sample source.
void stopTrainingForArchive(LiveData& live) {
    std::lock_guard<std::mutex> lock(live.mutex);
    if (!live.trainingActive) return;
    live.trainingActive = false;
    live.trainingPaused = false;
    live.trainingResting = false;
    live.restCountdown.reset();
    live.sessionFinishedAt = QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs);
    live.sessionNeedsSave = !live.sessionRepetitions.empty();
    live.repetitionDetector.reset();
    live.trainingMessage = "Trening zatrzymany; archiwizacja dostepnych wynikow.";
}

std::vector<std::string> scanSerialPortCandidates()
{
    auto ports = sensor::SerialCommunication::scanAvailablePorts();
    std::sort(ports.begin(), ports.end());
    return ports;
}


// Stage the whole response before replacing a previously valid patient list.
bool refreshPatientList(biofeedback::api::HttpApiClient& apiClient,
                        std::vector<std::string>& summaries, QStringList& ids,
                        QString& error)
{
    QJsonArray rows;
    if (!apiClient.listResources(QStringLiteral("patients"), rows, &error)) return false;
    std::vector<std::string> stagedSummaries;
    QStringList stagedIds;
    for (const QJsonValue& value : rows) {
        const QJsonObject patient = value.toObject();
        const QString id = patient.value(QStringLiteral("id")).toString().trimmed();
        if (!value.isObject() || id.isEmpty() || stagedIds.contains(id)) {
            error = QStringLiteral("INVALID_PATIENT_LIST");
            return false;
        }
        const QString label = patient.value(QStringLiteral("firstName")).toString() +
            QStringLiteral(" ") + patient.value(QStringLiteral("lastName")).toString();
        stagedSummaries.push_back((label + QStringLiteral(" [") + id + QStringLiteral("]")).toStdString());
        stagedIds.push_back(id);
    }
    summaries.swap(stagedSummaries);
    ids.swap(stagedIds);
    error.clear();
    return true;
}

void saveMeasurementSession(LiveData& live, biofeedback::api::HttpApiClient& apiClient)
{
    QJsonObject payload;
    quint64 droppedCount = 0;
    int submittedCount = 0;
    {
        std::lock_guard<std::mutex> lock(live.mutex);
        if ((live.measurementSamples.isEmpty() && live.measurementDroppedCount == 0) || live.measurementSaveInProgress) return;
        if (live.measurementReplayUnsafe) {
            live.measurementMessage = "Niezgodny identyfikator zapisu; wymagana weryfikacja serwera.";
            return;
        }
        // Freeze the exact prefix, timestamps and UUID until it is acknowledged.
        // A later sample must never change the request associated with this key.
        if (live.pendingMeasurementPayload.isEmpty()) {
            const QString startedAt = live.measurementStartedAt;
            if (startedAt.isEmpty()) {
                live.measurementMessage = "Brak czasu rozpoczecia; zachowano dane do weryfikacji.";
                return;
            }
            droppedCount = live.measurementDroppedCount;
            const QString patientId = live.measurementPatientId;
            live.pendingMeasurementPayload = QJsonObject{
                {QStringLiteral("client_request_id"), QUuid::createUuid().toString(QUuid::WithoutBraces)},
                {QStringLiteral("started_at"), startedAt},
                {QStringLiteral("finished_at"), QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs)},
                {QStringLiteral("patient_id"), patientId},
                {QStringLiteral("sample_count"), live.measurementSamples.size()},
                {QStringLiteral("samples"), live.measurementSamples},
                {QStringLiteral("source_client"), QStringLiteral("tui")},
                {QStringLiteral("dropped_sample_count"), static_cast<qint64>(droppedCount)},
                {QStringLiteral("status"), droppedCount > 0 ? QStringLiteral("incomplete") : QStringLiteral("completed")}
            };
        }
        payload = live.pendingMeasurementPayload;
        submittedCount = payload.value(QStringLiteral("sample_count")).toInt();
        droppedCount = static_cast<quint64>(payload.value(QStringLiteral("dropped_sample_count")).toDouble());
        live.measurementSaveInProgress = true;
    }
    QJsonObject stored;
    QString error;
    const bool saved = apiClient.supportsCreateReplay(&error) &&
        apiClient.createResource(QStringLiteral("measurements"), payload, stored, &error);
    std::lock_guard<std::mutex> lock(live.mutex);
    live.measurementSaveInProgress = false;
    if (!saved) {
        live.measurementMessage = "Blad archiwizacji; dane w pamieci: " + error.toStdString();
        return;
    }
    if (stored.value(QStringLiteral("id")) != payload.value(QStringLiteral("client_request_id"))) {
        live.measurementReplayUnsafe = true;
        live.measurementMessage = "Niezgodny identyfikator zapisu; wymagana weryfikacja serwera.";
        return;
    }
    if (submittedCount > 0 && !tui::acknowledgeMeasurementPrefix(live.measurementSamples, submittedCount)) {
        live.measurementMessage = "Niespojnosc bufora pomiarowego; nie usunieto danych.";
        return;
    }
    live.measurementDroppedCount -= droppedCount;
    live.pendingMeasurementPayload = QJsonObject();
    live.measurementMessage = droppedCount > 0
        ? "Zapis niekompletny; utracone probki: " + std::to_string(droppedCount)
        : "Zapis pomiaru potwierdzony.";
    if (live.measurementSamples.isEmpty() && live.measurementDroppedCount == 0) {
        live.measurementStartedAt.clear();
        live.measurementPatientId.clear();
    } else if (!live.measurementSamples.isEmpty()) {
        const auto first = live.measurementSamples.first().toObject();
        live.measurementStartedAt = QDateTime::fromMSecsSinceEpoch(
            static_cast<qint64>(first.value(QStringLiteral("timestamp_unix_ms")).toDouble()), Qt::UTC)
            .toString(Qt::ISODateWithMs);
    }
}

void saveTrainingSession(LiveData& live, biofeedback::api::HttpApiClient& apiClient)
{
    std::vector<LiveData::SessionRep> repetitions;
    QString startedAt, finishedAt, sessionRequestId, resultRequestId, serverSessionId;
    QString exercise;
    double targetForce = 0.0;
    int targetSeries = 0;
    int targetReps = 0;
    int completedSeries = 0;
    int completedReps = 0;
    QString patientId;
    {
        std::lock_guard<std::mutex> lock(live.mutex);
        if (!live.sessionNeedsSave || live.sessionSaved || live.sessionSaveAttempted ||
            live.sessionReplayUnsafe || live.sessionRepetitions.empty()) return;
        live.sessionSaveAttempted = true;
        repetitions = live.sessionRepetitions;
        startedAt = live.sessionStartedAt;
        if (live.sessionFinishedAt.isEmpty())
            live.sessionFinishedAt = QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs);
        finishedAt = live.sessionFinishedAt;
        sessionRequestId = live.sessionRequestId;
        resultRequestId = live.sessionResultRequestId;
        serverSessionId = live.sessionServerId;
        exercise = QString::fromStdString(live.exerciseName);
        targetForce = live.trainingTargetForceN;
        targetSeries = live.targetSeriesCount;
        targetReps = live.targetRepsPerSeries;
        completedSeries = live.completedSeries;
        completedReps = live.completedReps;
        patientId = live.sessionPatientId;
    }

    QJsonArray repetitionRecords;
    for (const auto& item : repetitions) {
        const auto& rep = item.measurement;
        repetitionRecords.append(QJsonObject{
            {QStringLiteral("series_index"), item.seriesIndex},
            {QStringLiteral("repetition_index"), item.repetitionIndex},
            {QStringLiteral("start_timestamp_ms"), static_cast<qint64>(rep.startTimestampMs)},
            {QStringLiteral("end_timestamp_ms"), static_cast<qint64>(rep.endTimestampMs)},
            {QStringLiteral("duration_ms"), static_cast<qint64>(rep.durationMs)},
            {QStringLiteral("time_to_peak_ms"), static_cast<qint64>(rep.timeToPeakMs)},
            {QStringLiteral("peak_force_n"), rep.peakForceN},
            {QStringLiteral("mean_force_n"), rep.meanForceN},
            {QStringLiteral("sample_count"), static_cast<qint64>(rep.sampleCount)},
            {QStringLiteral("target_achieved"), rep.peakForceN >= targetForce}
        });
    }

    const QJsonObject payload{
        {QStringLiteral("client_request_id"), sessionRequestId},
        {QStringLiteral("started_at"), startedAt},
        {QStringLiteral("finished_at"), finishedAt},
        {QStringLiteral("exercise_name"), exercise},
        {QStringLiteral("patient_id"), patientId},

        {QStringLiteral("target_force_n"), targetForce},
        {QStringLiteral("target_series_count"), targetSeries},
        {QStringLiteral("target_reps_per_series"), targetReps},
        {QStringLiteral("completed_series"), completedSeries},
        {QStringLiteral("completed_repetitions"), completedReps},
        {QStringLiteral("repetitions"), repetitionRecords},
        {QStringLiteral("source_client"), QStringLiteral("tui")}
    };

    QString error;
    if (!apiClient.supportsCreateReplay(&error)) {
        std::lock_guard<std::mutex> lock(live.mutex);
        live.trainingMessage = "Zapis oczekuje; serwer bez potwierdzonego trybu ponowien. R - ponow.";
        return;
    }
    if (serverSessionId.isEmpty()) {
        QJsonObject created;
        if (!apiClient.createResource(QStringLiteral("training-sessions"), payload, created, &error)) {
            std::lock_guard<std::mutex> lock(live.mutex);
            live.trainingMessage = "Sesja niezapisana: " + error.toStdString() + " | R - ponow.";
            return;
        }
        serverSessionId = created.value(QStringLiteral("id")).toString();
        std::lock_guard<std::mutex> lock(live.mutex);
        if (serverSessionId != sessionRequestId) {
            live.sessionReplayUnsafe = true;
            live.trainingMessage = "Niezgodny identyfikator sesji; wymagana weryfikacja serwera.";
            return;
        }
        live.sessionServerId = serverSessionId;
    }
    const QJsonObject resultPayload{
        {QStringLiteral("client_request_id"), resultRequestId},
        {QStringLiteral("training_session_id"), serverSessionId},
        {QStringLiteral("patient_id"), patientId},
        {QStringLiteral("exercise_name"), exercise},
        {QStringLiteral("completed_series"), completedSeries},
        {QStringLiteral("completed_repetitions"), completedReps},
        {QStringLiteral("target_force_n"), targetForce},
        {QStringLiteral("repetitions"), repetitionRecords},
        {QStringLiteral("source_client"), QStringLiteral("tui")}
    };
    QJsonObject storedResult;
    const bool resultSaved = apiClient.createResource(QStringLiteral("training-results"),
                                                       resultPayload, storedResult, &error);
    std::lock_guard<std::mutex> lock(live.mutex);
    if (!resultSaved) {
        live.trainingMessage = "Zapis czesciowy: sesja potwierdzona, wynik oczekuje. R - ponow.";
        return;
    }
    if (storedResult.value(QStringLiteral("id")).toString() != resultRequestId) {
        live.sessionReplayUnsafe = true;
        live.trainingMessage = "Niezgodny identyfikator wyniku; wymagana weryfikacja serwera.";
        return;
    }
    // Both independent writes are confirmed. Keep the pending session locked
    // until this point so a new exercise cannot replace its original data.
    live.sessionSaved = true;
    live.sessionNeedsSave = false;
    live.trainingMessage = "Sesja i wynik zapisane: " + serverSessionId.toStdString();
}

// ncurses' narrow addnstr length counts bytes, not terminal cells.
std::size_t prefixBytesForColumns(const std::string& text, int columns)
{
    std::mbstate_t state{};
    std::size_t offset = 0;
    int used = 0;
    while (offset < text.size()) {
        wchar_t value{};
        const auto bytes = std::mbrtowc(&value, text.data() + offset,
                                        text.size() - offset, &state);
        if (bytes == static_cast<std::size_t>(-2)) break; // incomplete final character
        if (bytes == static_cast<std::size_t>(-1)) {
            // Keep byte-based behavior on terminals without the text's encoding.
            return std::min(text.size(), static_cast<std::size_t>(columns));
        }
        if (bytes == 0) break;
        const int width = ::wcwidth(value);
        if (width < 0 || width > columns - used) break;
        offset += bytes;
        used += width;
    }
    return offset;
}

void drawText(int y, int x, const std::string& value, int maxWidth = -1)
{
    if (y < 0 || y >= LINES || x < 0 || x >= COLS) return;
    const int available = maxWidth < 0 ? COLS - x : std::min(maxWidth, COLS - x);
    if (available > 0) {
        const auto safe = tui::singleLineText(value);
        const auto bytes = prefixBytesForColumns(safe, available);
        if (bytes > 0) mvaddnstr(y, x, safe.c_str(), static_cast<int>(bytes));
    }
}

void drawPanel(int y, int x, int height, int width, const char* title)
{
    if (height < 3 || width < 4 || y < 0 || x < 0 ||
        y + height > LINES || x + width > COLS) return;
    attron(COLOR_PAIR(2));
    mvhline(y, x, ACS_HLINE, width);
    mvhline(y + height - 1, x, ACS_HLINE, width);
    mvvline(y, x, ACS_VLINE, height);
    mvvline(y, x + width - 1, ACS_VLINE, height);
    mvaddch(y, x, ACS_ULCORNER);
    mvaddch(y, x + width - 1, ACS_URCORNER);
    mvaddch(y + height - 1, x, ACS_LLCORNER);
    mvaddch(y + height - 1, x + width - 1, ACS_LRCORNER);
    attroff(COLOR_PAIR(2));
    attron(A_BOLD | COLOR_PAIR(3));
    drawText(y, x + 2, title, width - 4);
    attroff(A_BOLD | COLOR_PAIR(3));
}

// Caller holds live.mutex.
std::optional<double> currentForce(const LiveData& live, bool connected)
{
    const auto nowNs = static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count());
    if (!live.hasSample || !tui::isCurrentSample(live.latest, connected, nowNs)) return std::nullopt;
    return tui::forceInNewtons(live.latest);
}

std::string sampleValue(const LiveData& live, bool connected)
{
    std::lock_guard<std::mutex> lock(live.mutex);
    const auto forceN = currentForce(live, connected);
    if (!forceN) return "-- N";
    std::ostringstream value;
    value << std::fixed << std::setprecision(2) << *forceN << " N";
    return value.str();
}

void drawDashboard(const sensor::SerialCommunication& serial, const LiveData& live)
{
    const int left = 25;
    const int contentWidth = COLS - left - 2;
    const int panelWidth = std::max(22, (contentWidth - 3) / 2);
    const bool connected = serial.isConnected();
    drawPanel(3, left, 7, panelWidth, "STAN SYSTEMU");
    drawText(5, left + 2, "Aplikacja: uruchomiona", panelWidth - 4);
    drawText(6, left + 2, std::string("Czujnik: ") + (connected ? "polaczony" : "rozlaczony"), panelWidth - 4);
    drawText(7, left + 2, connected ? serial.getPortName() : "Port: --", panelWidth - 4);
    drawText(8, left + 2, "Sesja: oczekiwanie na pomiar", panelWidth - 4);

    drawPanel(3, left + panelWidth + 2, 7, panelWidth, "PODGLAD POMIARU");
    drawText(5, left + panelWidth + 4, std::string("Sila: ") + sampleValue(live, serial.isConnected()), panelWidth - 4);
    drawText(6, left + panelWidth + 4, "Probkowanie: wg konfiguracji urzadzenia", panelWidth - 4);
    drawText(7, left + panelWidth + 4, "Zrodlo: strumien szeregowy", panelWidth - 4);
    drawText(8, left + panelWidth + 4, connected ? "Dane: polaczenie aktywne" : "Dane: brak polaczenia", panelWidth - 4);

    drawPanel(11, left, 6, contentWidth, "SZYBKI DOSTEP");
    drawText(13, left + 2, "Wybierz modul z menu po lewej stronie.", contentWidth - 4);
    drawText(14, left + 2, "Pomiary i trening otrzymuja probki z tego samego adaptera.", contentWidth - 4);
    drawText(15, left + 2, "Karty pacjentow nie sa tworzone ani symulowane w TUI.", contentWidth - 4);
}

void drawModule(tui::Screen screen,
                const sensor::SerialCommunication& serial,
                const std::vector<std::string>& ports,
                std::size_t selectedPort,
                const LiveData& live,
                const std::vector<std::string>& patientSummaries,
                const QStringList& patientIds, bool patientListReady)
{
    const auto& info = tui::TuiModel::info(screen);
    const int x = 25;
    const int width = COLS - x - 2;
    drawPanel(3, x, LINES - 7, width, info.title);
    attron(A_BOLD | COLOR_PAIR(3));
    drawText(5, x + 2, info.subtitle, width - 4);
    attroff(A_BOLD | COLOR_PAIR(3));

    switch (screen) {
    case tui::Screen::Measurements: {
        std::vector<double> history;
        std::uint64_t sequence = 0;
        std::string quality = "brak probki";
        std::string archiveMessage;
        quint64 dropped = 0;
        {
            std::lock_guard<std::mutex> lock(live.mutex);
            history = live.recentForceN;
            archiveMessage = live.measurementMessage;
            dropped = live.measurementDroppedCount;
            if (live.hasSample) {
                sequence = live.latest.sequence;
                quality = live.lastSampleQuality.toStdString();
            }
        }
        const bool connected = serial.isConnected();
        const auto value = sampleValue(live, connected);
        drawText(8, x + 2, !connected ? "Brak polaczenia z czujnikiem."
                     : value == "-- N" ? "Brak aktualnej poprawnej probki." : "Czujnik polaczony - odczyt na zywo.");
        drawText(10, x + 2, std::string("Sila: ") + value);
        drawText(9, x + 2, "Jakosc probki: " + quality, width - 4);
        drawText(11, x + 2, "Sekwencja: " + std::to_string(sequence), width - 4);
        drawText(12, x + 2, dropped > 0
            ? "NIEKOMPLETNY POMIAR: utracone probki " + std::to_string(dropped)
            : archiveMessage, width - 4);
        drawText(13, x + 2, "Historia sily [N], ostatnie probki:");
        const int graphWidth = std::max(8, width - 6);
        const std::size_t shown = std::min<std::size_t>(history.size(), static_cast<std::size_t>(graphWidth));
        double maxForce = 1.0;
        for (std::size_t i = history.size() - shown; i < history.size(); ++i)
            maxForce = std::max(maxForce, history[i]);
        for (std::size_t i = 0; i < shown && 15 + static_cast<int>(i) < LINES - 5; ++i) {
            const double ratio = std::max(0.0, history[history.size() - shown + i] / maxForce);
            const int bar = static_cast<int>(ratio * std::max(1, graphWidth - 12));
            drawText(15 + static_cast<int>(i), x + 2,
                     std::string(8, ' ') + std::string(static_cast<std::size_t>(bar), '#'));
        }
        break;
    }
    case tui::Screen::Patients: {
        QString selectedPatientId;
        bool selectionLocked = serial.isConnected();
        {
            std::lock_guard<std::mutex> lock(live.mutex);
            selectedPatientId = live.selectedPatientId;
            selectionLocked = selectionLocked || live.trainingActive || live.sessionNeedsSave || !live.measurementSamples.isEmpty() || live.measurementDroppedCount != 0;
        }
        drawText(8, x + 2, patientListReady
            ? "Karty ze wspolnego repozytorium."
            : "Lista nieaktualna lub niedostepna.", width - 4);
        drawText(9, x + 2, patientListReady ? "R - odswiez." : "R - ponow odczyt.", width - 4);
        if (patientSummaries.empty()) {
            drawText(10, x + 2, "Brak widocznych kart pacjentow.", width - 4);
            drawText(11, x + 2, "Lista jest pusta lub brak dostepu.", width - 4);
        } else {
            const auto capacity = static_cast<std::size_t>(std::max(0, LINES - (selectionLocked ? 18 : 17)));
            const int selection = patientIds.indexOf(selectedPatientId);
            const auto first = tui::TuiModel::visibleWindowStart(patientSummaries.size(), capacity,
                                      selection < 0 ? 0 : static_cast<std::size_t>(selection));
            const auto visible = std::min(capacity, patientSummaries.size() - first);
            for (std::size_t row = 0; row < visible; ++row) {
                const auto i = first + row;
                const std::string& summary = patientSummaries[i];
                const bool selected = i < static_cast<std::size_t>(patientIds.size()) && !selectedPatientId.isEmpty() &&
                    patientIds.at(static_cast<int>(i)) == selectedPatientId;
                drawText(10 + static_cast<int>(row), x + 2,
                         std::string(selected ? "[WYBRANY] " : "          ") + summary, width - 4);
            }
            if (visible && patientSummaries.size() > visible)
                drawText(10 + static_cast<int>(visible), x + 2, "Pozycje " +
                         std::to_string(first + 1) + "-" + std::to_string(first + visible) + "/" +
                         std::to_string(patientSummaries.size()), width - 4);
        }
        if (selectionLocked) {
            drawText(LINES - 7, x + 2, "Zmiana pacjenta zablokowana.", width - 4);
            drawText(LINES - 6, x + 2, "Do zakonczenia i zapisu sesji.", width - 4);
        } else {
            drawText(LINES - 6, x + 2, "Lewo/prawo: pacjent. A: bez przypisania.", width - 4);
        }
        break;
    }
    case tui::Screen::Training: {
        bool active = false, paused = false;
        double target = 0.0;
        int series = 0, reps = 0, totalSeries = 0, totalReps = 0, repsInSeries = 0;
        int restSeconds = 0, restRemaining = 0;
        bool resting = false;
        std::string exerciseName;
        std::string message;
        biofeedback::training::SeriesSummary last;
        {
            std::lock_guard<std::mutex> lock(live.mutex);
            active = live.trainingActive;
            paused = live.trainingPaused;
            target = live.trainingTargetForceN;
            series = live.completedSeries;
            reps = live.completedReps;
            totalSeries = live.targetSeriesCount;
            totalReps = live.targetRepsPerSeries;
            repsInSeries = static_cast<int>(live.currentSeries.size());
            restSeconds = live.restSeconds;
            restRemaining = live.restCountdown.remainingSeconds();
            resting = live.trainingResting;
            exerciseName = live.exerciseName;
            message = live.trainingMessage;
            last = live.lastSeries;
        }
        drawText(8, x + 2, std::string("Sesja: ") + (!active ? "zakonczona / bezczynna" : (paused ? "pauza" : "aktywna")));
        drawText(9, x + 2, "Cwiczenie: " + exerciseName, width - 4);
        drawText(10, x + 2, "Cel: " + std::to_string(static_cast<int>(target)) + " N | Serie: " +
                 std::to_string(series) + "/" + std::to_string(totalSeries) +
                 " | Powtorzenia: " + std::to_string(reps) + "/" +
                 std::to_string(totalSeries * totalReps));
        drawText(12, x + 2, "Plan: " + std::to_string(totalSeries) + " serie x " +
                 std::to_string(totalReps) + " powt. | biezaca seria: " +
                 std::to_string(repsInSeries) + "/" + std::to_string(totalReps));
        drawText(14, x + 2, "Ostatnia seria: " + std::to_string(last.repetitionCount) +
                 " powt. | sredni szczyt: " +
                 std::to_string(static_cast<int>(last.averagePeakForceN)) + " N | CV: " +
                 std::to_string(static_cast<int>(last.peakForceCoefficientOfVariationPercent)) + "%");
        drawText(16, x + 2, "Odpoczynek: " + std::to_string(restSeconds) + " s" +
                 (resting ? " | pozostalo: " + std::to_string(restRemaining) + " s" : " | gotowy"));
        drawText(17, x + 2, "Plan: [/] serie, ,/. powt., +/- cel, ;/' odpoczynek +/- 5 s.");
        drawText(19, x + 2, message, width - 4);
        break;
    }
    case tui::Screen::Devices: {
        drawText(8, x + 2, "Wykryte porty szeregowe:");
        const int availableRows = std::max(0, std::min(4, LINES - 16));
        if (ports.empty()) {
            drawText(10, x + 2, "Nie znaleziono dostepnych portow.");
        } else {
            const auto first = tui::TuiModel::visibleWindowStart(ports.size(),
                                        static_cast<std::size_t>(availableRows),
                                        selectedPort < ports.size() ? selectedPort : 0);
            for (std::size_t i = first; i < ports.size() && i - first < static_cast<std::size_t>(availableRows); ++i) {
                const int y = 10 + static_cast<int>(i - first);
                if (i == selectedPort) attron(A_REVERSE | A_BOLD);
                drawText(y, x + 2, ports[i]);
                if (i == selectedPort) attroff(A_REVERSE | A_BOLD);
            }
        }
        const std::string state = serial.isConnected()
            ? std::string("Polaczono: ") + serial.getPortName()
            : selectedPort >= ports.size() ? "Stan: rozlaczono; wybierz port."
                                          : "Stan: rozlaczono";
        drawText(LINES - 7, x + 2, state, width - 4);
        {
            std::lock_guard<std::mutex> lock(live.mutex);
            drawText(LINES - 6, x + 2, live.measurementMessage, width - 4);
        }
        break;
    }
    case tui::Screen::Diagnostics: {
        std::uint64_t validSamples = 0, invalidSamples = 0;
        QString quality;
        double peak = 0.0, mean = 0.0;
        std::uint32_t duration = 0, timeToPeak = 0;
        {
            std::lock_guard<std::mutex> lock(live.mutex);
            validSamples = live.validSampleCount;
            invalidSamples = live.invalidSampleCount;
            quality = live.lastSampleQuality;
            peak = live.lastPeakForceN;
            mean = live.lastMeanForceN;
            duration = live.lastRepDurationMs;
            timeToPeak = live.lastTimeToPeakMs;
        }
        drawText(8, x + 2, "Interfejs terminalowy: aktywny", width - 4);
        drawText(10, x + 2, serial.isConnected() ? "Adapter szeregowy: polaczony" : "Adapter szeregowy: rozlaczony", width - 4);
        drawText(11, x + 2, "Probki poprawne: " + std::to_string(validSamples), width - 4);
        drawText(12, x + 2, "Probki odrzucone: " + std::to_string(invalidSamples), width - 4);
        drawText(13, x + 2, "Jakosc ostatniej probki: " + quality.toStdString(), width - 4);
        drawText(14, x + 2, "Ostatnie powtorzenie", width - 4);
        drawText(15, x + 2, "Szczyt " + std::to_string(peak) + " N", width - 4);
        drawText(16, x + 2, "Srednia " + std::to_string(mean) + " N", width - 4);
        drawText(17, x + 2, "Czas " + std::to_string(duration) + " ms", width - 4);
        drawText(18, x + 2, "Do szczytu " + std::to_string(timeToPeak) + " ms", width - 4);
        drawText(19, x + 2, "Historia: repozytorium serwera danych", width - 4);
        break;
    }
    case tui::Screen::Settings:
        drawText(8, x + 2, "Nawigacja: strzalki, Home/End, Enter", width - 4);
        drawText(9, x + 2, "Wyjscie: Q lub Esc", width - 4);
        drawText(10, x + 2, "Urzadzenia: lewo/prawo, R - skanuj", width - 4);
        drawText(11, x + 2, "C - polacz, D - rozlacz", width - 4);
        drawText(12, x + 2, "Predkosc transmisji: 115200 baud", width - 4);
        break;
    case tui::Screen::Dashboard:
        drawDashboard(serial, live);
        break;
    }
}

void draw(std::size_t selected,
          std::size_t active,
          const sensor::SerialCommunication& serial,
          const std::vector<std::string>& ports,
          std::size_t selectedPort,
          const LiveData& live,
          const std::vector<std::string>& patientSummaries,
          const QStringList& patientIds, bool patientListReady,
          const std::string& exitWarning)
{
    erase();
    if (LINES < kMinimumRows || COLS < kMinimumColumns) {
        drawText(0, 0, "Powieksz terminal do co najmniej 72 x 25.");
        drawText(1, 0, "Q/Esc - bezpieczna proba zapisu i wyjscia.");
        if (!exitWarning.empty()) drawText(2, 0, "Dane oczekuja. Powieksz terminal.");
        refresh();
        return;
    }
    attron(A_BOLD | COLOR_PAIR(1));
    mvhline(0, 0, ' ', COLS);
    drawText(0, 2, "BIOFEEDBACK  /  TERMINAL WORKSPACE");
    attroff(A_BOLD | COLOR_PAIR(1));
    drawText(1, 2, "Interfejs TUI | wspolny adapter szeregowy");
    drawPanel(3, 1, LINES - 7, 22, "MODULY");
    const auto& screens = tui::TuiModel::screens();
    for (std::size_t i = 0; i < screens.size(); ++i) {
        const int y = 5 + static_cast<int>(i);
        const bool highlighted = i == selected;
        const std::string selection = highlighted ? "> " : "  ";
        const std::string marker = i == active ? "* " : "  ";
        if (highlighted) attron(A_REVERSE | A_BOLD);
        drawText(y, 3, selection + marker + screens[i].title, 18);
        if (highlighted) attroff(A_REVERSE | A_BOLD);
    }
    const int legendRow = 6 + static_cast<int>(screens.size());
    drawText(legendRow, 3, "> Zaznaczony", 18);
    drawText(legendRow + 1, 3, "* Otwarty", 18);
    drawModule(screens[active].id, serial, ports, selectedPort, live, patientSummaries, patientIds, patientListReady);
    attron(COLOR_PAIR(1));
    mvhline(LINES - 4, 0, ' ', COLS);
    drawText(LINES - 4, 2, tui::TuiModel::navigationHint());
    mvhline(LINES - 3, 0, ' ', COLS);
    drawText(LINES - 3, 2, tui::TuiModel::moduleHint(screens[active].id));
    attroff(COLOR_PAIR(1));
    if (!exitWarning.empty()) {
        attron(A_BOLD);
        drawText(LINES - 2, 2, exitWarning);
        attroff(A_BOLD);
    }
    refresh();
}
}

int main(int argc, char** argv)
{
    QCoreApplication::setOrganizationName("Biofeedback");
    QCoreApplication::setApplicationName("Biofeedback");
    QCoreApplication::setApplicationVersion(QString::fromLatin1(BIOFEEDBACK_BUILD_VERSION));
    if (argc > 1) {
        const std::string option(argv[1]);
        if (option == "--version") {
            std::puts("Biofeedback TUI " BIOFEEDBACK_BUILD_VERSION);
            return EXIT_SUCCESS;
        }
        if (option == "--help") {
            std::puts("Biofeedback TUI " BIOFEEDBACK_BUILD_VERSION);
            std::puts("Usage: biofeedback_tui [--help|--version|--status|--list-ports]");
            std::puts("Without options: open the interactive terminal interface.");
            std::puts("Up/Down or Home/End select a module; Enter opens it.");
            return EXIT_SUCCESS;
        }
        if (option == "--status") {
            std::puts("TUI: ready");
            std::puts("Sensor: disconnected (interactive connection required)");
            std::puts("Measurement: idle");
            return EXIT_SUCCESS;
        }
        if (option == "--list-ports") {
            const auto ports = scanSerialPortCandidates();
            if (ports.empty()) std::puts("No serial port candidates found.");
            else for (const auto& port : ports) std::cout << port << std::endl;
            return EXIT_SUCCESS;
        }
        std::fputs("Unknown option. Use --help for available commands.\n", stderr);
        return EXIT_FAILURE;
    }

    // Interactive HTTP requests need a Qt event dispatcher before login.
    QCoreApplication application(argc, argv);
    auto apiClient = authenticateTuiUser();
    if (!apiClient) return EXIT_FAILURE;

    std::vector<std::string> patientSummaries;
    QStringList patientIds;
    QString patientLoadError;
    bool patientListReady = refreshPatientList(*apiClient, patientSummaries, patientIds, patientLoadError);

    std::setlocale(LC_ALL, "");
    core::DebugManager::instance().setConsoleOutputEnabled(false);
    sensor::SerialCommunication serial;
    serial.setVerbose(false);
    LiveData live;
    int selectedPatientIndex = -1;
    auto measurementEngine = std::make_shared<biofeedback::measurement::MeasurementEngine>();
    // Firmware calibration is reported in grams. The shared engine normalizes
    // it to kilograms; presentation and training convert kg to SI force (N).
    sensor::MeasurementSerialAdapter measurementAdapter(serial, measurementEngine, "tui-hx711", "g");
    const auto measurementToken = measurementEngine->subscribe([&live](const biofeedback::measurement::MeasurementSample& sample) {
        std::lock_guard<std::mutex> lock(live.mutex);
        live.latest = sample;
        live.hasSample = true;
        live.lastSampleQuality = QString::fromLatin1(biofeedback::measurement::qualityName(sample.quality));
        const auto convertedForce = tui::forceInNewtons(sample);
        if (!convertedForce) {
            if (sample.isValid()) live.lastSampleQuality = QStringLiteral("invalid_force");
            ++live.invalidSampleCount;
            if (live.trainingActive && !live.trainingPaused && !live.trainingResting) {
                biofeedback::training::RepetitionRecord discarded;
                live.repetitionDetector.process(sample.deviceTimestampMs, 0.0, false, discarded);
            }
            return;
        }
        const double forceN = *convertedForce;
        ++live.validSampleCount;
        if (live.measurementSamples.size() < 100000) {
            live.measurementSamples.append(QJsonObject{
                {QStringLiteral("timestamp_ms"), static_cast<qint64>(sample.deviceTimestampMs)},
                {QStringLiteral("timestamp_unix_ms"), static_cast<qint64>(sample.timestampUnixMs)},
                {QStringLiteral("force_n"), forceN},
                {QStringLiteral("quality"), QString::fromLatin1(biofeedback::measurement::qualityName(sample.quality))}
            });
        } else {
            ++live.measurementDroppedCount;
            live.measurementMessage = "UWAGA: pelny bufor; pomiar niekompletny.";
        }
        live.recentForceN.push_back(forceN);
        if (live.recentForceN.size() > 120) live.recentForceN.erase(live.recentForceN.begin());
        if (!live.trainingActive || live.trainingPaused || live.trainingResting) return;
        biofeedback::training::RepetitionRecord repetition;
        if (!live.repetitionDetector.process(sample.deviceTimestampMs, forceN, true, repetition))
            return;
        live.currentSeries.push_back(repetition);
        live.sessionRepetitions.push_back({live.completedSeries + 1,
            static_cast<int>(live.currentSeries.size()), repetition});
        live.lastPeakForceN = repetition.peakForceN;
        live.lastMeanForceN = repetition.meanForceN;
        live.lastRepDurationMs = repetition.durationMs;
        live.lastTimeToPeakMs = repetition.timeToPeakMs;
        ++live.completedReps;
        if (static_cast<int>(live.currentSeries.size()) >= live.targetRepsPerSeries) {
            live.lastSeries = biofeedback::training::summarizeSeries(
                live.currentSeries, live.trainingTargetForceN);
            live.currentSeries.clear();
            ++live.completedSeries;
            live.repetitionDetector.setTargetForce(live.trainingTargetForceN);
            if (live.completedSeries >= live.targetSeriesCount) {
                live.trainingActive = false;
                live.trainingPaused = false;
                live.trainingMessage = "Plan treningowy wykonany.";
                live.sessionFinishedAt = QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs);
                live.sessionNeedsSave = true;
            } else if (live.restSeconds > 0) {
                live.trainingResting = true;
                live.restCountdown.start(live.restSeconds, tui::RestCountdown::Clock::now());
                live.trainingMessage = "Seria zakonczona - trwa odpoczynek.";
            }
        }
    });
    auto ports = scanSerialPortCandidates();
    std::size_t selectedPort = 0;

    initscr();
    if (has_colors()) {
        start_color();
        use_default_colors();
        init_pair(1, COLOR_WHITE, COLOR_BLUE);
        init_pair(2, COLOR_CYAN, -1);
        init_pair(3, COLOR_YELLOW, -1);
    }
    cbreak();
    noecho();
    keypad(stdscr, TRUE);
    curs_set(0);
    timeout(250);

    if (LINES < kMinimumRows || COLS < kMinimumColumns) {
        endwin();
        measurementEngine->unsubscribe(measurementToken);
        std::fprintf(stderr, "Terminal must be at least %dx%d characters.\n", kMinimumColumns, kMinimumRows);
        return EXIT_FAILURE;
    }

    std::size_t selected = 0;
    std::size_t active = 0;
    bool running = true;
    bool exitPending = false, discardArmed = false, forcedExit = false;
    std::string exitWarning;
    while (running) {
        // Also stop on a transport disconnect not initiated by the operator.
        if (!serial.isConnected()) stopTrainingForArchive(live);
        else {
            std::lock_guard<std::mutex> lock(live.mutex);
            if (live.trainingActive && !live.trainingPaused && !currentForce(live, true)) {
                live.trainingPaused = true;
                if (live.trainingResting)
                    live.restCountdown.pause(tui::RestCountdown::Clock::now());
                live.repetitionDetector.reset();
                live.trainingMessage = "Brak aktualnej probki. Trening wstrzymany; P - wznow po odzyskaniu sygnalu.";
            }
        }
        draw(selected, active, serial, ports, selectedPort, live, patientSummaries, patientIds, patientListReady, exitWarning);
        int key = getch();
        if (LINES < kMinimumRows || COLS < kMinimumColumns) {
            // Do not accept hidden controls, including destructive discard.
            if (key != 'q' && key != 'Q' && key != 27) key = ERR;
            discardArmed = false;
        }
        if (key != ERR && key != 'x' && key != 'X' && key != 'q' && key != 'Q' && key != 27) {
            exitPending = false;
            discardArmed = false;
            exitWarning.clear();
        }
        switch (key) {
        case KEY_UP:
            selected = tui::TuiModel::clampSelection(static_cast<int>(selected) - 1);
            break;
        case KEY_DOWN:
            selected = tui::TuiModel::clampSelection(static_cast<int>(selected) + 1);
            break;
        case KEY_HOME: selected = 0; break;
        case KEY_END: selected = tui::TuiModel::screenCount() - 1; break;
        case KEY_ENTER:
        case 10:
        case 13: active = selected; break;
        case KEY_LEFT:
            if (active == static_cast<std::size_t>(tui::Screen::Patients) && patientListReady && !patientIds.isEmpty()) {
                const bool connected = serial.isConnected();
                std::lock_guard<std::mutex> lock(live.mutex);
                if (connected || live.trainingActive || live.sessionNeedsSave || !live.measurementSamples.isEmpty() || live.measurementDroppedCount != 0) break;
                selectedPatientIndex = selectedPatientIndex <= 0
                    ? patientIds.size() - 1 : selectedPatientIndex - 1;
                const auto nextId = patientIds.at(selectedPatientIndex);
                if (nextId != live.selectedPatientId) clearPatientPresentation(live);
                live.selectedPatientId = nextId;
            } else if (active == static_cast<std::size_t>(tui::Screen::Devices) && selectedPort > 0) {
                --selectedPort;
            }
            break;
        case KEY_RIGHT:
            if (active == static_cast<std::size_t>(tui::Screen::Patients) && patientListReady && !patientIds.isEmpty()) {
                const bool connected = serial.isConnected();
                std::lock_guard<std::mutex> lock(live.mutex);
                if (connected || live.trainingActive || live.sessionNeedsSave || !live.measurementSamples.isEmpty() || live.measurementDroppedCount != 0) break;
                selectedPatientIndex = (selectedPatientIndex + 1) % patientIds.size();
                const auto nextId = patientIds.at(selectedPatientIndex);
                if (nextId != live.selectedPatientId) clearPatientPresentation(live);
                live.selectedPatientId = nextId;
            } else if (active == static_cast<std::size_t>(tui::Screen::Devices) && !ports.empty()) {
                if (selectedPort >= ports.size()) selectedPort = 0;
                else if (selectedPort + 1 < ports.size()) ++selectedPort;
            }
            break;
        case 'a':
        case 'A':
            if (active == static_cast<std::size_t>(tui::Screen::Patients)) {
                const bool connected = serial.isConnected();
                std::lock_guard<std::mutex> lock(live.mutex);
                if (connected || live.trainingActive || live.sessionNeedsSave ||
                    !live.measurementSamples.isEmpty() || live.measurementDroppedCount != 0) break;
                if (!live.selectedPatientId.isEmpty()) clearPatientPresentation(live);
                live.selectedPatientId.clear();
                selectedPatientIndex = -1;
            }
            break;
        case 'r':
        case 'R':
            if (active == static_cast<std::size_t>(tui::Screen::Devices)) {
                const auto previousPort = selectedPort < ports.size() ? ports[selectedPort] : std::string{};
                ports = scanSerialPortCandidates();
                const auto found = std::find(ports.begin(), ports.end(), previousPort);
                // Do not silently select a different sensor when device enumeration changes.
                selectedPort = found == ports.end() ? ports.size()
                    : static_cast<std::size_t>(found - ports.begin());
            } else if (active == static_cast<std::size_t>(tui::Screen::Patients)) {
                const bool connected = serial.isConnected();
                {
                    std::lock_guard<std::mutex> lock(live.mutex);
                    if (connected || live.trainingActive || live.sessionNeedsSave ||
                        !live.measurementSamples.isEmpty() || live.measurementDroppedCount != 0) break;
                }
                patientListReady = refreshPatientList(*apiClient, patientSummaries, patientIds, patientLoadError);
                if (patientListReady) {
                    std::lock_guard<std::mutex> lock(live.mutex);
                    selectedPatientIndex = patientIds.indexOf(live.selectedPatientId);
                    if (selectedPatientIndex < 0 && !live.selectedPatientId.isEmpty()) clearPatientPresentation(live);
                    if (selectedPatientIndex < 0) live.selectedPatientId.clear();
                }
            } else if (active == static_cast<std::size_t>(tui::Screen::Training)) {
                std::lock_guard<std::mutex> lock(live.mutex);
                if (live.sessionNeedsSave && !live.sessionSaved && !live.sessionReplayUnsafe)
                    live.sessionSaveAttempted = false;
            }
            break;
        case 'c':
        case 'C':
            if (active == static_cast<std::size_t>(tui::Screen::Devices) &&
                !serial.isConnected() && selectedPort < ports.size()) {
                {
                    std::lock_guard<std::mutex> lock(live.mutex);
                    if (!live.measurementSamples.isEmpty() || live.measurementDroppedCount != 0) {
                        live.measurementMessage = "Najpierw zapisz poprzedni pomiar klawiszem D.";
                        break;
                    }
                    if (!patientListReady && !live.selectedPatientId.isEmpty()) {
                        live.measurementMessage = "Odswiez liste pacjentow przed nowym pomiarem.";
                        break;
                    }
                }
                if (serial.connect(ports[selectedPort], sensor::protocol::DefaultBaudRate)) {
                    {
                        std::lock_guard<std::mutex> lock(live.mutex);
                        if (live.measurementSamples.isEmpty()) {
                            live.measurementStartedAt = QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs);
                            live.measurementPatientId = live.selectedPatientId;
                            live.measurementMessage.clear();
                            // A newly connected acquisition must not display another session's samples.
                            live.hasSample = false;
                            live.latest = {};
                            live.recentForceN.clear();
                            live.lastSampleQuality = QStringLiteral("brak probki");
                        }
                    }
                    serial.startAsyncReading();
                }
            }
            break;
        case 'd':
        case 'D':
            if (active == static_cast<std::size_t>(tui::Screen::Devices)) {
                stopTrainingForArchive(live);
                if (serial.isConnected()) serial.disconnect();
                saveMeasurementSession(live, *apiClient);
            }
            break;
        case 's':
        case 'S':
            if (active == static_cast<std::size_t>(tui::Screen::Training)) {
                std::lock_guard<std::mutex> lock(live.mutex);
                if (!live.trainingActive) {
                    if (live.sessionNeedsSave) {
                        live.trainingMessage = "Najpierw potwierdz poprzednia sesje i wynik. R - ponow.";
                    } else if (!serial.isConnected()) {
                        live.trainingMessage = "Najpierw polacz czujnik w module Urzadzenia.";
                    } else if (!currentForce(live, true)) {
                        live.trainingMessage = "Poczekaj na aktualna poprawna probke skalibrowanego czujnika.";
                    } else {
                        live.trainingActive = true;
                        live.trainingPaused = false;
                        live.completedSeries = 0;
                        live.completedReps = 0;
                        live.currentSeries.clear();
                        live.sessionRepetitions.clear();
                        live.sessionStartedAt = QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs);
                        live.sessionFinishedAt.clear();
                        live.sessionRequestId = QUuid::createUuid().toString(QUuid::WithoutBraces);
                        live.sessionResultRequestId = QUuid::createUuid().toString(QUuid::WithoutBraces);
                        live.sessionServerId.clear();
                        live.sessionReplayUnsafe = false;
                        live.sessionPatientId = live.selectedPatientId;
                        live.lastSeries = {};
                        live.trainingResting = false;
                        live.restCountdown.reset();
                        live.sessionNeedsSave = false;
                        live.sessionSaved = false;
                        live.sessionSaveAttempted = false;
                        live.trainingMessage = "Trening aktywny - wykonuj pelne cykle napiecia i zwolnienia.";
                        live.repetitionDetector.setTargetForce(live.trainingTargetForceN);
                    }
                } else {
                    live.trainingActive = false;
                    live.trainingPaused = false;
                    live.trainingResting = false;
                    live.restCountdown.reset();
                    live.sessionFinishedAt = QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs);
                    live.sessionNeedsSave = !live.sessionRepetitions.empty();
                    live.trainingMessage = "Sesja zatrzymana przez operatora.";
                    live.repetitionDetector.reset();
                }
            }
            break;
        case 'p':
        case 'P':
            if (active == static_cast<std::size_t>(tui::Screen::Training)) {
                std::lock_guard<std::mutex> lock(live.mutex);
                if (live.trainingActive) {
                    if (live.trainingPaused && !currentForce(live, serial.isConnected())) {
                        live.trainingMessage = "Nie mozna wznowic bez aktualnej poprawnej probki.";
                        break;
                    }
                    live.trainingPaused = !live.trainingPaused;
                    live.trainingMessage = live.trainingPaused ? "Trening wstrzymany." : "Trening wznowiony.";
                    if (live.trainingResting) {
                        const auto now = tui::RestCountdown::Clock::now();
                        if (live.trainingPaused) live.restCountdown.pause(now);
                        else live.restCountdown.resume(now);
                    }
                    live.repetitionDetector.reset();
                }
            }
            break;
        case '+':
        case '=':
            if (active == static_cast<std::size_t>(tui::Screen::Training)) {
                std::lock_guard<std::mutex> lock(live.mutex);
                if (!live.trainingActive && !live.sessionNeedsSave) {
                    live.trainingTargetForceN = std::min(500.0, live.trainingTargetForceN + 5.0);
                    live.repetitionDetector.setTargetForce(live.trainingTargetForceN);
                }
            }
            break;
        case '-':
        case '_':
            if (active == static_cast<std::size_t>(tui::Screen::Training)) {
                std::lock_guard<std::mutex> lock(live.mutex);
                if (!live.trainingActive && !live.sessionNeedsSave) {
                    live.trainingTargetForceN = std::max(5.0, live.trainingTargetForceN - 5.0);
                    live.repetitionDetector.setTargetForce(live.trainingTargetForceN);
                }
            }
            break;
        case '[':
            if (active == static_cast<std::size_t>(tui::Screen::Training)) {
                std::lock_guard<std::mutex> lock(live.mutex);
                if (!live.trainingActive && !live.sessionNeedsSave) live.targetSeriesCount = std::max(1, live.targetSeriesCount - 1);
            }
            break;
        case ']':
            if (active == static_cast<std::size_t>(tui::Screen::Training)) {
                std::lock_guard<std::mutex> lock(live.mutex);
                if (!live.trainingActive && !live.sessionNeedsSave) live.targetSeriesCount = std::min(10, live.targetSeriesCount + 1);
            }
            break;
        case 'e':
        case 'E':
            if (active == static_cast<std::size_t>(tui::Screen::Training)) {
                std::lock_guard<std::mutex> lock(live.mutex);
                if (!live.trainingActive && !live.sessionNeedsSave) {
                    static const char* names[] = {
                        "Uscisk dloni", "Zgiecie nadgarstka",
                        "Prostowanie nadgarstka", "Cwiczenie ogolne"
                    };
                    live.exercisePresetIndex = (live.exercisePresetIndex + 1) % 4;
                    live.exerciseName = names[live.exercisePresetIndex];
                }
            }
            break;
        case ',':
            if (active == static_cast<std::size_t>(tui::Screen::Training)) {
                std::lock_guard<std::mutex> lock(live.mutex);
                if (!live.trainingActive && !live.sessionNeedsSave) live.targetRepsPerSeries = std::max(1, live.targetRepsPerSeries - 1);
            }
            break;
        case '.':
            if (active == static_cast<std::size_t>(tui::Screen::Training)) {
                std::lock_guard<std::mutex> lock(live.mutex);
                if (!live.trainingActive && !live.sessionNeedsSave) live.targetRepsPerSeries = std::min(50, live.targetRepsPerSeries + 1);
            }
            break;
        case ';':
            if (active == static_cast<std::size_t>(tui::Screen::Training)) {
                std::lock_guard<std::mutex> lock(live.mutex);
                if (!live.trainingActive && !live.sessionNeedsSave) live.restSeconds = std::max(0, live.restSeconds - 5);
            }
            break;
        case 39:
            if (active == static_cast<std::size_t>(tui::Screen::Training)) {
                std::lock_guard<std::mutex> lock(live.mutex);
                if (!live.trainingActive && !live.sessionNeedsSave) live.restSeconds = std::min(600, live.restSeconds + 5);
            }
            break;
        case 'q':
        case 'Q':
        case 27: {
            discardArmed = false;
            stopTrainingForArchive(live);
            // disconnect joins the serial reader; no acquisition is started
            // while the pending archive is being confirmed.
            serial.disconnect();
            saveMeasurementSession(live, *apiClient);
            {
                std::lock_guard<std::mutex> lock(live.mutex);
                if (live.sessionNeedsSave && !live.sessionReplayUnsafe)
                    live.sessionSaveAttempted = false;
            }
            saveTrainingSession(live, *apiClient);
            {
                std::lock_guard<std::mutex> lock(live.mutex);
                exitPending = !live.measurementSamples.isEmpty() ||
                    live.measurementDroppedCount != 0 || live.sessionNeedsSave;
            }
            if (exitPending) {
                exitWarning = "DANE NIEZAPISANE. Q - ponow, X dwukrotnie - wyjdz z utrata danych.";
            } else {
                running = false;
            }
            break;
        }
        case 'x':
        case 'X':
            if (exitPending) {
                if (discardArmed) {
                    forcedExit = true;
                    running = false;
                } else {
                    discardArmed = true;
                    exitWarning = "UWAGA: ponow X tylko aby porzucic niezapisane dane.";
                }
            }
            break;
        default:
            break;
        }
        {
            std::lock_guard<std::mutex> lock(live.mutex);
            if (live.trainingResting && !live.trainingPaused) {
                live.restCountdown.update(tui::RestCountdown::Clock::now());
                if (live.restCountdown.remainingSeconds() == 0) {
                    live.trainingResting = false;
                    live.trainingMessage = "Odpoczynek zakonczony - rozpoczyna sie kolejna seria.";
                }
            }
        }
        if (running) saveTrainingSession(live, *apiClient);
    }

    serial.disconnect();
    endwin();
    measurementEngine->unsubscribe(measurementToken);
    apiClient->logout();
    if (forcedExit) std::cerr << "Uzytkownik potwierdzil wyjscie z niezapisanymi danymi.\n";
    return forcedExit ? EXIT_FAILURE : EXIT_SUCCESS;
}
