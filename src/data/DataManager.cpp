/**
 * @file DataManager.cpp
 * @brief Comprehensive data management system with encryption support
 * 
 * This module provides robust data persistence for medical biofeedback application.
 * It handles patient records, exercises, training plans, and measurement results.
 * 
 * FEATURES:
 * - JSON serialization/deserialization with proper escaping
 * - Optional AES-256-GCM encryption for patient-linked data (required by production configuration)
 * - File existence checking and safe deletion
 * - Directory listing capabilities
 * - Import/export functionality
 * - Comprehensive logging with configurable levels
 * - Thread-safe operations with mutex protection
 * - Detailed statistics tracking
 * 
 * ERROR HANDLING:
 * - All file operations are wrapped with error checking
 * - Encryption failures are caught and handled gracefully
 * - Invalid JSON data returns empty/default objects
 * - Detailed error logging via logMessage() method
 * - Exception safety with try-catch blocks
 * 
 * THREAD SAFETY:
 * - Log operations are protected by mutex
 * - Statistics use atomic counters
 * - External synchronization may still be required for complex operations
 * 
 * @section DEBUG_FLAGS Debug Flags
 * Enable verbose logging by setting DEBUG_DATA_MANAGER to true
 */

#include "data/DataManager.hpp"
#include <openssl/crypto.h>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <cstring>
#include <limits>
#include <cmath>
#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QSaveFile>
#include <chrono>
#include <iomanip>
#include <ctime>
#include <thread>


// ============================================================================
// DEBUG CONFIGURATION FLAGS
// ============================================================================

/// Enable detailed debug logging for all data operations
constexpr bool DEBUG_DATA_MANAGER = false;

/// Enable verbose JSON parsing debug output
constexpr bool DEBUG_JSON_PARSING = false;

/// Enable encryption/decryption operation logging
constexpr bool DEBUG_ENCRYPTION_OPS = false;

/// Enable file I/O operation debugging
constexpr bool DEBUG_FILE_IO = false;

/// Maximum number of retry attempts for file operations
// constexpr int MAX_FILE_RETRY_COUNT = 3;  // Defined in header

/// Delay between retries in milliseconds
// constexpr int FILE_RETRY_DELAY_MS = 50;  // Defined in header

namespace {

// ============================================================================
// ANONYMOUS NAMESPACE - HELPER FUNCTIONS
// ============================================================================

/**
 * @brief Gets current timestamp as formatted string
 * @return Timestamp in format YYYY-MM-DD HH:MM:SS.mmm
 */
std::string getCurrentTimestamp() {
    auto now = std::chrono::system_clock::now();
    auto time_t_now = std::chrono::system_clock::to_time_t(now);
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        now.time_since_epoch()) % 1000;
    
    std::ostringstream oss;
    oss << std::put_time(std::localtime(&time_t_now), "%Y-%m-%d %H:%M:%S");
    oss << '.' << std::setfill('0') << std::setw(3) << ms.count();
    return oss.str();
}


/**
 * @brief Escapes special characters in JSON string values
 * @param input Raw string to escape
 * @return Escaped string safe for JSON embedding
 * 
 * Handles all JSON special characters: quotes, backslashes, control chars
 * Uses switch statement for optimal performance
 */
std::string escapeJsonStringValue(const std::string& input) {
    if (input.empty()) {
        return "";
    }
    
    std::string output;
    output.reserve(input.size() + 10); // Reserve extra space for escapes

    for (const char c : input) {
        switch (c) {
            case '"': output += "\\\""; break;
            case '\\': output += "\\\\"; break;
            case '\b': output += "\\b"; break;
            case '\f': output += "\\f"; break;
            case '\n': output += "\\n"; break;
            case '\r': output += "\\r"; break;
            case '\t': output += "\\t"; break;
            default: 
                // Only add printable ASCII characters
                if (static_cast<unsigned char>(c) >= 32) {
                    output += c;
                } else {
                    // Convert non-printable to Unicode escape
                    char buf[8];
                    snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned char>(c));
                    output += buf;
                }
                break;
        }
    }

    return output;
}

/**
 * @brief Finds the closing quote of a JSON string, handling escaped quotes
 * @param text Full JSON text
 * @param start Starting position (should be after opening quote)
 * @return Position of closing quote, or std::string::npos if not found
 * 
 * Properly handles escaped quotes (\" and \\") by counting backslashes
 */
size_t findStringTerminator(const std::string& text, const size_t start) {
    if (start >= text.size()) {
        return std::string::npos;
    }
    
    for (size_t i = start; i < text.size(); ++i) {
        if (text[i] != '"') {
            continue;
        }

        // Count preceding backslashes to determine if quote is escaped
        size_t backslashes = 0;
        for (size_t j = i; j > 0 && text[j - 1] == '\\'; --j) {
            ++backslashes;
        }

        // Even number of backslashes means quote is not escaped
        if (backslashes % 2 == 0) {
            return i;
        }
    }

    return std::string::npos;
}

/**
 * @brief Splits JSON array into individual object strings
 * @param arrayJson JSON array text
 * @return Vector of individual JSON object strings
 * 
 * Handles nested objects and strings correctly by tracking depth
 * and string state
 */
std::vector<std::string> splitJsonObjectsFromArray(const std::string& arrayJson) {
    std::vector<std::string> objects;
    
    if (arrayJson.empty()) {
#if DEBUG_JSON_PARSING
        std::cout << "[JSON_PARSER] Empty array JSON provided" << std::endl;
#endif
        return objects;
    }
    
    bool inString = false;
    int depth = 0;
    size_t objectStart = std::string::npos;

    for (size_t i = 0; i < arrayJson.size(); ++i) {
        const char c = arrayJson[i];

        // Handle string boundaries
        if (c == '"') {
            size_t backslashes = 0;
            for (size_t j = i; j > 0 && arrayJson[j - 1] == '\\'; --j) {
                ++backslashes;
            }
            if (backslashes % 2 == 0) {
                inString = !inString;
            }
        }

        // Skip content inside strings
        if (inString) {
            continue;
        }

        // Track object depth
        if (c == '{') {
            if (depth == 0) {
                objectStart = i;
            }
            ++depth;
        } else if (c == '}') {
            --depth;
            if (depth == 0 && objectStart != std::string::npos) {
                std::string obj = arrayJson.substr(objectStart, i - objectStart + 1);
                objects.push_back(obj);
#if DEBUG_JSON_PARSING
                std::cout << "[JSON_PARSER] Extracted object #" << objects.size() 
                          << " (" << obj.size() << " bytes)" << std::endl;
#endif
                objectStart = std::string::npos;
            }
        }
    }

#if DEBUG_JSON_PARSING
    std::cout << "[JSON_PARSER] Total objects extracted: " << objects.size() << std::endl;
#endif
    return objects;
}

bool writeFileAtomically(const std::string& path, const std::string& data)
{
    if (path.empty() || data.size() > static_cast<std::size_t>(std::numeric_limits<int>::max()))
        return false;

    const QString target = QString::fromUtf8(path.data(), static_cast<int>(path.size()));
    QSaveFile file(target);
    file.setDirectWriteFallback(false);
    if (!file.open(QIODevice::WriteOnly))
        return false;

    if (!file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner)) {
        file.cancelWriting();
        return false;
    }

    const QByteArray payload(data.data(), static_cast<int>(data.size()));
    if (file.write(payload) != payload.size()) {
        file.cancelWriting();
        return false;
    }

    if (!file.commit())
        return false;

    return QFile::setPermissions(target,
        QFileDevice::ReadOwner | QFileDevice::WriteOwner);
}

} // anonymous namespace

// ============================================================================
// DataManagerStatistics IMPLEMENTATION
// ============================================================================

std::string DataManagerStatistics::getSummary() const {
    std::ostringstream oss;
    oss << "=== DataManager Statistics Summary ===" << std::endl;
    oss << "Files Read:        " << filesRead.load() << std::endl;
    oss << "Files Written:     " << filesWritten.load() << std::endl;
    oss << "Encryption Ops:    " << encryptionOps.load() << std::endl;
    oss << "Decryption Ops:    " << decryptionOps.load() << std::endl;
    oss << "JSON Parse Ops:    " << jsonParseOps.load() << std::endl;
    oss << "JSON Serialize Ops:" << jsonSerializeOps.load() << std::endl;
    oss << "Errors:            " << errors.load() << std::endl;
    oss << "Retries:           " << retries.load() << std::endl;
    
    size_t total = filesRead.load() + filesWritten.load() + encryptionOps.load() + 
                   decryptionOps.load() + jsonParseOps.load() + jsonSerializeOps.load();
    oss << "Total Operations:  " << total << std::endl;
    
    if (total > 0) {
        double errorRate = (static_cast<double>(errors.load()) / total) * 100.0;
        oss << "Error Rate:        " << std::fixed << std::setprecision(2) << errorRate << "%" << std::endl;
    }
    
    oss << "===================================" << std::endl;
    return oss.str();
}

// ==================== Implementacja PatientData ====================

/**
 * @brief Konwertuje dane pacjenta do formatu JSON
 * @return String z danymi w formacie JSON
 * 
 * UWAGA: Wszystkie pola tekstowe są automatycznie escapowane
 * aby zapobiec błędom parsowania przy specjalnych znakach
 * 
 * ERROR HANDLING:
 * - Wyjątki są łapane i logowane
 * - W przypadku błędu zwracany jest pusty obiekt JSON "{}"
 */
std::string PatientData::toJson() const {
    try {
        std::ostringstream json;
        json << "{\n";
        json << "  \"id\": \"" << escapeJsonStringValue(id) << "\",\n";
        json << "  \"firstName\": \"" << escapeJsonStringValue(firstName) << "\",\n";
        json << "  \"lastName\": \"" << escapeJsonStringValue(lastName) << "\",\n";
        json << "  \"pesel\": \"" << escapeJsonStringValue(pesel) << "\",\n";
        json << "  \"birthDate\": \"" << escapeJsonStringValue(birthDate) << "\",\n";
        json << "  \"gender\": \"" << escapeJsonStringValue(gender) << "\",\n";
        json << "  \"phoneNumber\": \"" << escapeJsonStringValue(phoneNumber) << "\",\n";
        json << "  \"email\": \"" << escapeJsonStringValue(email) << "\",\n";
        json << "  \"address\": \"" << escapeJsonStringValue(address) << "\",\n";
        json << "  \"medicalHistory\": \"" << escapeJsonStringValue(medicalHistory) << "\"\n";
        json << "}";
        
#if DEBUG_DATA_MANAGER
        // Logowanie tylko rozmiaru danych, nie treści (dane wrażliwe)
        std::cout << "[" << getCurrentTimestamp() << "] [DATA_MANAGER] [VERBOSE] PatientData serialized to JSON (" 
                  << json.str().size() << " bytes)" << std::endl;
#endif
        
        return json.str();
    } catch (const std::exception&) {
        std::cerr << "[" << getCurrentTimestamp() << "] [DATA_MANAGER] [ERROR] Failed to serialize PatientData" 
                  << std::endl;
        return "{}"; // Return empty JSON object on error
    } catch (...) {
        std::cerr << "[" << getCurrentTimestamp() << "] [DATA_MANAGER] [CRITICAL] Unknown exception during PatientData serialization" 
                  << std::endl;
        return "{}";
    }
}

/**
 * @brief Parsuje dane pacjenta z formatu JSON
 * @param json String z danymi w formacie JSON
 * @return Obiekt PatientData (pusty jeśli parsing nie powiedzie się)
 * 
 * ERROR HANDLING:
 * - Nieprawidłowy JSON zwraca pusty obiekt PatientData
 * - Brakujące pola są inicjalizowane domyślnymi wartościami
 * - Błędy są logowane ale nie powodują wyjątków
 */
PatientData PatientData::fromJson(const std::string& json) {
    PatientData patient;
    
    if (json.empty()) {
#if DEBUG_DATA_MANAGER
        std::cout << "[" << getCurrentTimestamp() << "] [DATA_MANAGER] [WARNING] Empty JSON provided for PatientData parsing" 
                  << std::endl;
#endif
        return patient;
    }
    
    try {
        QJsonParseError error;
        const auto document=QJsonDocument::fromJson(QByteArray::fromStdString(json),&error);
        if (error.error!=QJsonParseError::NoError || !document.isObject()) return {};
        const auto object=document.object();
        const auto id=object.value(QStringLiteral("id"));
        if (!id.isString() || id.toString().trimmed().isEmpty()) return {};
        const auto field=[&](const char* name) {
            const auto value=object.value(QString::fromLatin1(name));
            if (!value.isUndefined() && !value.isString())
                throw std::invalid_argument("Invalid patient field type");
            return value.toString().toStdString();
        };
        patient.id=field("id");
        patient.firstName=field("firstName");
        patient.lastName=field("lastName");
        patient.pesel=field("pesel");
        patient.birthDate=field("birthDate");
        patient.gender=field("gender");
        patient.phoneNumber=field("phoneNumber");
        patient.email=field("email");
        patient.address=field("address");
        patient.medicalHistory=field("medicalHistory");
        
#if DEBUG_DATA_MANAGER
        std::cout << "[" << getCurrentTimestamp() << "] [DATA_MANAGER] [DEBUG] PatientData parsed successfully" 
                  << std::endl;
#endif
        
    } catch (const std::exception&) {
        std::cerr << "[" << getCurrentTimestamp() << "] [DATA_MANAGER] [ERROR] Exception during PatientData parsing" 
                  << std::endl;
        // Return empty patient object on error
        patient = PatientData();
    } catch (...) {
        std::cerr << "[" << getCurrentTimestamp() << "] [DATA_MANAGER] [CRITICAL] Unknown exception during PatientData parsing" 
                  << std::endl;
        patient = PatientData();
    }
    
    return patient;
}

// ==================== Implementacja Exercise ====================

std::string Exercise::toJson() const {
    std::ostringstream json;
    json << "{\n";
    json << "  \"id\": \"" << escapeJsonStringValue(id) << "\",\n";
    json << "  \"name\": \"" << escapeJsonStringValue(name) << "\",\n";
    json << "  \"description\": \"" << escapeJsonStringValue(description) << "\",\n";
    json << "  \"category\": \"" << escapeJsonStringValue(category) << "\",\n";
    json << "  \"sets\": " << sets << ",\n";
    json << "  \"reps\": " << reps << ",\n";
    json << "  \"weight\": " << weight << ",\n";
    json << "  \"notes\": \"" << escapeJsonStringValue(notes) << "\"\n";
    json << "}";
    return json.str();
}

namespace {
bool parseExercise(const QJsonObject& object, Exercise& result) {
    Exercise candidate{};
    const auto textField=[&](const char* key,std::string& value) {
        const auto field=object.value(QString::fromLatin1(key));
        if (field.isUndefined()) return true;
        if (!field.isString()) return false;
        value=field.toString().toStdString();
        return true;
    };
    const auto intField=[&](const char* key,int& value) {
        const auto field=object.value(QString::fromLatin1(key));
        if (field.isUndefined()) return true;
        const double number=field.toDouble(-1);
        if (!field.isDouble() || !std::isfinite(number) || number<0 ||
            number>std::numeric_limits<int>::max() || std::floor(number)!=number) return false;
        value=static_cast<int>(number); return true;
    };
    const auto weight=object.value(QStringLiteral("weight"));
    if (!textField("id",candidate.id) || !textField("name",candidate.name) ||
        (candidate.id.empty() && candidate.name.empty()) ||
        !textField("description",candidate.description) || !textField("category",candidate.category) ||
        !textField("notes",candidate.notes) || !intField("sets",candidate.sets) ||
        !intField("reps",candidate.reps) ||
        (!weight.isUndefined() && (!weight.isDouble() || !std::isfinite(weight.toDouble())))) return false;
    candidate.weight=weight.toDouble();
    result=std::move(candidate); return true;
}
}

Exercise Exercise::fromJson(const std::string& json) {
    QJsonParseError error;
    const auto document=QJsonDocument::fromJson(QByteArray::fromStdString(json),&error);
    Exercise result{};
    if (error.error==QJsonParseError::NoError && document.isObject())
        (void)parseExercise(document.object(),result);
    return result;
}

// ==================== Implementacja ExerciseResult ====================

std::string ExerciseResult::toJson() const {
    std::ostringstream json;
    json << "{\n";
    json << "  \"id\": \"" << escapeJsonStringValue(id) << "\",\n";
    json << "  \"patientId\": \"" << escapeJsonStringValue(patientId) << "\",\n";
    json << "  \"exerciseId\": \"" << escapeJsonStringValue(exerciseId) << "\",\n";
    json << "  \"date\": \"" << escapeJsonStringValue(date) << "\",\n";
    json << "  \"completedSets\": " << completedSets << ",\n";
    json << "  \"completedReps\": " << completedReps << ",\n";
    json << "  \"actualWeight\": " << actualWeight << ",\n";
    json << "  \"rating\": \"" << escapeJsonStringValue(rating) << "\",\n";
    json << "  \"notes\": \"" << escapeJsonStringValue(notes) << "\"\n";
    json << "}";
    return json.str();
}

namespace {
bool parseExerciseResult(const QJsonObject& object, ExerciseResult& result) {
    ExerciseResult candidate{};
    const auto textField=[&](const char* key, std::string& value, bool required) {
        const auto field=object.value(QString::fromLatin1(key));
        if (field.isUndefined() && !required) return true;
        if (!field.isString() || (required && field.toString().trimmed().isEmpty())) return false;
        value=field.toString().toStdString();
        return true;
    };
    const auto intField=[&](const char* key,int& value) {
        const auto field=object.value(QString::fromLatin1(key));
        const double number=field.toDouble(-1.0);
        if (!field.isDouble() || !std::isfinite(number) || number<0 ||
            number>std::numeric_limits<int>::max() || std::floor(number)!=number) return false;
        value=static_cast<int>(number);
        return true;
    };
    const auto weight=object.value(QStringLiteral("actualWeight"));
    if (!textField("id",candidate.id,true) ||
        !textField("patientId",candidate.patientId,true) ||
        !textField("exerciseId",candidate.exerciseId,true) ||
        !textField("date",candidate.date,false) ||
        !textField("rating",candidate.rating,false) ||
        !textField("notes",candidate.notes,false) ||
        !intField("completedSets",candidate.completedSets) ||
        !intField("completedReps",candidate.completedReps) ||
        !weight.isDouble() || !std::isfinite(weight.toDouble())) return false;
    candidate.actualWeight=weight.toDouble();
    result=std::move(candidate);
    return true;
}
}

ExerciseResult ExerciseResult::fromJson(const std::string& json) {
    QJsonParseError error;
    const auto document=QJsonDocument::fromJson(QByteArray::fromStdString(json),&error);
    ExerciseResult result{};
    if (error.error==QJsonParseError::NoError && document.isObject())
        (void)parseExerciseResult(document.object(),result);
    return result;
}

// ==================== Implementacja TrainingPlan ====================

std::string TrainingPlan::toJson() const {
    std::ostringstream json;
    json << "{\n";
    json << "  \"id\": \"" << escapeJsonStringValue(id) << "\",\n";
    json << "  \"patientId\": \"" << escapeJsonStringValue(patientId) << "\",\n";
    json << "  \"name\": \"" << escapeJsonStringValue(name) << "\",\n";
    json << "  \"description\": \"" << escapeJsonStringValue(description) << "\",\n";
    json << "  \"startDate\": \"" << escapeJsonStringValue(startDate) << "\",\n";
    json << "  \"endDate\": \"" << escapeJsonStringValue(endDate) << "\",\n";
    json << "  \"exercises\": [\n";
    
    for (size_t i = 0; i < exercises.size(); ++i) {
        json << "    " << exercises[i].toJson();
        if (i < exercises.size() - 1) {
            json << ",";
        }
        json << "\n";
    }
    
    json << "  ]\n";
    json << "}";
    return json.str();
}

TrainingPlan TrainingPlan::fromJson(const std::string& json) {
    QJsonParseError error;
    const auto document=QJsonDocument::fromJson(QByteArray::fromStdString(json),&error);
    if (error.error!=QJsonParseError::NoError || !document.isObject()) return {};
    const auto object=document.object();
    TrainingPlan plan{};
    const auto field=[&](const char* key,std::string& value) {
        const auto item=object.value(QString::fromLatin1(key));
        if (item.isUndefined()) return true;
        if (!item.isString()) return false;
        value=item.toString().toStdString(); return true;
    };
    if (!field("id",plan.id) || plan.id.empty() ||
        !field("patientId",plan.patientId) || !field("name",plan.name) ||
        !field("description",plan.description) || !field("startDate",plan.startDate) ||
        !field("endDate",plan.endDate)) return {};
    const auto exercises=object.value(QStringLiteral("exercises"));
    // Preserve compatibility with plans written before the exercise array existed.
    if (exercises.isUndefined()) return plan;
    if (!exercises.isArray()) return {};
    for (const auto& entry : exercises.toArray()) {
        Exercise exercise{};
        if (!entry.isObject() || !parseExercise(entry.toObject(),exercise)) return {};
        plan.exercises.push_back(std::move(exercise));
    }
    return plan;
}

// ==================== Implementacja DataManager ====================

/**
 * @brief Konstruktor DataManager
 * 
 * Inicjalizuje wszystkie pola domyślnymi wartościami:
 * - encryptionEnabled = false
 * - minimumLogLevel = DEBUG
 * - consoleOutputEnabled = true
 */
DataManager::DataManager() 
    : encryptionKey()
    , encryptionEnabled(false)
    , minimumLogLevel(DataManagerLogLevel::WARNING)
    , consoleOutputEnabled(false)
    , logMutex()
    , statistics() 
{
    logMessage(DataManagerLogLevel::VERBOSE, "DataManager constructed", "DataManager::DataManager");
}

/**
 * @brief Destruktor DataManager
 * 
 * Zapewnia bezpieczne czyszczenie zasobów
 */
DataManager::~DataManager() {
    clearEncryptionKey();
    logMessage(DataManagerLogLevel::VERBOSE, "DataManager destructed", "DataManager::~DataManager");
}

// ============================================================================
// LOGGING CONFIGURATION METHODS
// ============================================================================

void DataManager::setMinimumLogLevel(DataManagerLogLevel level) {
    {
        std::lock_guard<std::mutex> lock(logMutex);
        minimumLogLevel = level;
    }
    logMessage(DataManagerLogLevel::INFO,
               "Minimum log level set to " + logLevelToString(level),
               "DataManager::setMinimumLogLevel");
}

DataManagerLogLevel DataManager::getMinimumLogLevel() const {
    std::lock_guard<std::mutex> lock(logMutex);
    return minimumLogLevel;
}

void DataManager::setConsoleOutputEnabled(bool enabled) {
    {
        std::lock_guard<std::mutex> lock(logMutex);
        consoleOutputEnabled = enabled;
    }
    logMessage(DataManagerLogLevel::INFO,
               "Console output " + std::string(enabled ? "enabled" : "disabled"),
               "DataManager::setConsoleOutputEnabled");
}

bool DataManager::isConsoleOutputEnabled() const {
    std::lock_guard<std::mutex> lock(logMutex);
    return consoleOutputEnabled;
}

// ============================================================================
// STATISTICS METHODS
// ============================================================================

const DataManagerStatistics& DataManager::getStatistics() const {
    return statistics;
}

void DataManager::resetStatistics() {
    statistics.reset();
    logMessage(DataManagerLogLevel::INFO, "Statistics reset", "DataManager::resetStatistics");
}

std::string DataManager::getStatisticsSummary() const {
    return statistics.getSummary();
}

// ============================================================================
// ENCRYPTION METHODS
// ============================================================================

void DataManager::setEncryptionKey(const std::string& key) {
    {
        std::lock_guard<std::mutex> lock(logMutex);
        if (!encryptionKey.empty()) OPENSSL_cleanse(encryptionKey.data(), encryptionKey.size());
        encryptionKey = key.size() >= 32 ? key : std::string();
        // Configuring a key is an explicit request for protection. A rejected
        // replacement must not silently switch storage to plaintext.
        encryptionEnabled = true;
    }
    if (key.size() >= 32) {
        statistics.encryptionOps++;
        logMessage(DataManagerLogLevel::INFO,
                   "Encryption key set (" + std::to_string(key.size()) + " chars)",
                   "DataManager::setEncryptionKey");
    } else {
        logMessage(DataManagerLogLevel::WARNING, "Encryption key missing or shorter than 32 bytes",
                   "DataManager::setEncryptionKey");
    }
}

void DataManager::clearEncryptionKey() {
    {
        std::lock_guard<std::mutex> lock(logMutex);
        if (!encryptionKey.empty()) OPENSSL_cleanse(encryptionKey.data(), encryptionKey.size());
        encryptionKey.clear();
        // Keep the requested policy; only an explicit disable allows plaintext.
    }
    logMessage(DataManagerLogLevel::INFO, "Encryption key cleared",
               "DataManager::clearEncryptionKey");
}

bool DataManager::isEncryptionEnabled() const {
    return encryptionEnabled;
}

bool DataManager::setEncryptionEnabled(bool enabled) {
    bool ready = false;
    {
        std::lock_guard<std::mutex> lock(logMutex);
        encryptionEnabled = enabled;
        ready = !enabled || !encryptionKey.empty();
    }
    if (!ready) {
        logMessage(DataManagerLogLevel::ERROR, "Encryption required but no valid key is configured; writes blocked", "DataManager::setEncryptionEnabled");
    }
    return ready;
}

// ============================================================================
// PATIENT DATA METHODS
// ============================================================================

bool DataManager::savePatientData(const PatientData& patient, const std::string& filename, bool encrypt) {
    (void)encrypt;
    if (encryptionEnabled && encryptionKey.empty()) { ++statistics.errors; return false; }
    try {
        const std::string serialized = patient.toJson();
        if (PatientData::fromJson(serialized).id.empty()) { ++statistics.errors; return false; }
        const std::string payload = encryptionEnabled ? Encryption::encrypt(serialized, encryptionKey) : serialized;
        const bool ok = writeFile(filename, payload);
        if (ok) { ++statistics.filesWritten; if (encryptionEnabled) ++statistics.encryptionOps; ++statistics.jsonSerializeOps; }
        else ++statistics.errors;
        return ok;
    } catch (...) { ++statistics.errors; return false; }
}

PatientData DataManager::loadPatientData(const std::string& filename, bool decrypt) {
    (void)decrypt;
    PatientData patient;
    (void)readPatientData(filename,patient);
    return patient;
}

DataManager::PatientReadStatus DataManager::readPatientData(const std::string& filename, PatientData& patient) {
    using Status=PatientReadStatus;
    const auto fail=[this](Status status) { ++statistics.errors; return status; };
    if (encryptionEnabled && encryptionKey.empty()) return fail(Status::EncryptionRequired);
    try {
        const QFileInfo info(QString::fromStdString(filename));
        if (!info.exists()) return Status::NotFound;
        if (!info.isFile() || info.size()<0 ||
            static_cast<quint64>(info.size())>MAX_FILE_SIZE_BYTES) return fail(Status::ReadFailed);
        if (info.size()==0) return fail(Status::InvalidRecord);
        const std::string stored=readFile(filename);
        if (stored.empty()) return fail(Status::ReadFailed);
        const bool encryptedFile=stored.rfind("BFENC:v1:",0)==0;
        if (encryptionEnabled && !encryptedFile) return fail(Status::EncryptionRequired);
        std::string plaintext;
        try { plaintext=encryptedFile ? Encryption::decrypt(stored,encryptionKey) : stored; }
        catch (...) { return fail(Status::DecryptionFailed); }
        auto candidate=PatientData::fromJson(plaintext);
        if (candidate.id.empty()) return fail(Status::InvalidRecord);
        patient=std::move(candidate);
        ++statistics.filesRead;
        if (encryptedFile) ++statistics.decryptionOps;
        ++statistics.jsonParseOps;
        return Status::Ok;
    } catch (...) { return fail(Status::ReadFailed); }
}

bool DataManager::saveExercises(const std::vector<Exercise>& exercises, const std::string& filename, bool encrypt) {
    (void)encrypt; // Legacy flag cannot override the configured protection policy.
    if (encryptionEnabled && encryptionKey.empty()) { ++statistics.errors; return false; }
    try {
        std::ostringstream json;
        json << "[\n";
        for (std::size_t i = 0; i < exercises.size(); ++i) {
            const auto serialized=exercises[i].toJson();
            const auto checked=Exercise::fromJson(serialized);
            if (checked.id.empty() && checked.name.empty()) { ++statistics.errors; return false; }
            json << "  " << serialized;
            if (i + 1 < exercises.size()) json << ",";
            json << "\n";
        }
        json << "]";
        const std::string serialized = json.str();
        return writeFile(filename, encryptionEnabled ? Encryption::encrypt(serialized, encryptionKey) : serialized);
    } catch (...) { ++statistics.errors; return false; }
}

std::vector<Exercise> DataManager::loadExercises(const std::string& filename, bool decrypt) {
    (void)decrypt;
    std::vector<Exercise> exercises;
    if (encryptionEnabled && encryptionKey.empty()) { ++statistics.errors; return exercises; }
    try {
        const std::string stored = readFile(filename);
        if (stored.empty()) return exercises;
        const bool encryptedFile = stored.rfind("BFENC:v1:", 0) == 0;
        if (encryptionEnabled && !encryptedFile) { ++statistics.errors; return exercises; }
        const std::string content = encryptedFile ? Encryption::decrypt(stored, encryptionKey) : stored;
        QJsonParseError error;
        const auto document=QJsonDocument::fromJson(QByteArray::fromStdString(content),&error);
        if (error.error!=QJsonParseError::NoError || !document.isArray()) { ++statistics.errors; return {}; }
        for (const auto& entry : document.array()) {
            Exercise exercise{};
            if (!entry.isObject() || !parseExercise(entry.toObject(),exercise)) {
                ++statistics.errors; return {};
            }
            exercises.push_back(std::move(exercise));
        }
    } catch (...) { ++statistics.errors; exercises.clear(); }
    return exercises;
}

bool DataManager::saveExerciseResults(const std::vector<ExerciseResult>& results, const std::string& filename, bool encrypt) {
    (void)encrypt;
    if (encryptionEnabled && encryptionKey.empty()) return false;
    try {
        std::ostringstream json; json << "[\n";
        for (std::size_t i=0;i<results.size();++i) {
            const auto serialized=results[i].toJson();
            if (ExerciseResult::fromJson(serialized).id.empty()) { ++statistics.errors; return false; }
            json << "  " << serialized;
            if (i+1<results.size()) json << ",";
            json << "\n";
        }
        json << "]";
        const std::string serialized = json.str();
        return writeFile(filename, encryptionEnabled ? Encryption::encrypt(serialized, encryptionKey) : serialized);
    } catch (...) { ++statistics.errors; return false; }
}

std::vector<ExerciseResult> DataManager::loadExerciseResults(const std::string& filename, bool decrypt) {
    (void)decrypt;
    std::vector<ExerciseResult> results;
    if (encryptionEnabled && encryptionKey.empty()) return results;
    try {
        const std::string encrypted=readFile(filename);
        if (encrypted.empty()) return results;
        const bool encryptedFile = encrypted.rfind("BFENC:v1:", 0) == 0;
        if (encryptionEnabled && !encryptedFile) { ++statistics.errors; return results; }
        const std::string content = encryptedFile ? Encryption::decrypt(encrypted, encryptionKey) : encrypted;
        QJsonParseError error;
        const auto document=QJsonDocument::fromJson(QByteArray::fromStdString(content),&error);
        if (error.error!=QJsonParseError::NoError || !document.isArray()) {
            ++statistics.errors; return {};
        }
        for (const auto& entry : document.array()) {
            ExerciseResult result{};
            if (!entry.isObject() || !parseExerciseResult(entry.toObject(),result)) {
                ++statistics.errors; return {};
            }
            results.push_back(std::move(result));
        }
    } catch (...) { ++statistics.errors; results.clear(); }
    return results;
}

bool DataManager::saveTrainingPlan(const TrainingPlan& plan, const std::string& filename, bool encrypt) {
    (void)encrypt;
    if (encryptionEnabled && encryptionKey.empty()) return false;
    try {
        const std::string serialized=plan.toJson();
        if (TrainingPlan::fromJson(serialized).id.empty()) { ++statistics.errors; return false; }
        return writeFile(filename,encryptionEnabled ? Encryption::encrypt(serialized,encryptionKey) : serialized);
    }
    catch (...) { ++statistics.errors; return false; }
}

TrainingPlan DataManager::loadTrainingPlan(const std::string& filename, bool decrypt) {
    (void)decrypt;
    if (encryptionEnabled && encryptionKey.empty()) return TrainingPlan();
    try {
        const std::string encrypted=readFile(filename);
        if(encrypted.empty())return TrainingPlan();
        const bool encryptedFile = encrypted.rfind("BFENC:v1:", 0) == 0;
        if (encryptionEnabled && !encryptedFile) { ++statistics.errors; return TrainingPlan(); }
        const std::string plaintext = encryptedFile ? Encryption::decrypt(encrypted, encryptionKey) : encrypted;
        auto plan=TrainingPlan::fromJson(plaintext);
        if (plan.id.empty()) ++statistics.errors;
        return plan;
    } catch (...) { ++statistics.errors; return TrainingPlan(); }
}

bool DataManager::fileExists(const std::string& filename) const {
    return QFileInfo::exists(QString::fromUtf8(filename.data(), static_cast<int>(filename.size())));
}

bool DataManager::deleteFile(const std::string& filename) {
    return QFile::remove(QString::fromUtf8(filename.data(), static_cast<int>(filename.size())));
}

std::vector<std::string> DataManager::listFiles(const std::string& directory) const {
    std::vector<std::string> files;
    const QDir dir(QString::fromUtf8(directory.data(), static_cast<int>(directory.size())));
    const QStringList entries = dir.entryList(QDir::Files | QDir::NoDotAndDotDot, QDir::Name);
    files.reserve(static_cast<std::size_t>(entries.size()));
    for (const QString& entry : entries)
        files.push_back(entry.toUtf8().toStdString());
    return files;
}

bool DataManager::exportToJson(const std::string& data, const std::string& filename) {
    if (encryptionEnabled && encryptionKey.empty()) return false;
    try { return writeFile(filename, encryptionEnabled ? Encryption::encrypt(data, encryptionKey) : data); }
    catch (...) { ++statistics.errors; return false; }
}

std::string DataManager::importFromJson(const std::string& filename) {
    if (encryptionEnabled && encryptionKey.empty()) return "";
    try {
        const std::string value=readFile(filename);
        if (value.empty()) return "";
        const bool encryptedFile = value.rfind("BFENC:v1:", 0) == 0;
        if (encryptionEnabled && !encryptedFile) return "";
        return encryptedFile ? Encryption::decrypt(value, encryptionKey) : value;
    }
    catch (...) { ++statistics.errors; return ""; }
}

std::string DataManager::readFile(const std::string& filename) const {
    try {
#if DEBUG_FILE_IO
        logMessage(DataManagerLogLevel::DEBUG, 
                   "Reading file", 
                   "DataManager::readFile");
#endif
        
        // Use Qt file metadata and bounded reads for portable Linux/Windows behavior.
        const QString path = QString::fromStdString(filename);
        const QFileInfo info(path);
        if (!info.exists() || !info.isFile() || info.size() < 0 ||
            static_cast<quint64>(info.size()) > MAX_FILE_SIZE_BYTES) {
            logMessage(DataManagerLogLevel::WARNING,
                       "File is missing, not regular, or too large",
                       "DataManager::readFile");
            return "";
        }

        QFile file(path);
        if (!file.open(QIODevice::ReadOnly)) {
            logMessage(DataManagerLogLevel::WARNING,
                       "Cannot open file for reading",
                       "DataManager::readFile");
            return "";
        }

        const QByteArray bytes = file.read(static_cast<qint64>(MAX_FILE_SIZE_BYTES) + 1);
        if (file.error() != QFileDevice::NoError ||
            static_cast<size_t>(bytes.size()) > MAX_FILE_SIZE_BYTES) {
            logMessage(DataManagerLogLevel::ERROR,
                       "Error or size limit exceeded while reading file",
                       "DataManager::readFile");
            return "";
        }
        const std::string content(bytes.constData(), static_cast<size_t>(bytes.size()));
        
#if DEBUG_FILE_IO
        logMessage(DataManagerLogLevel::VERBOSE, 
                   "File read successfully (" + std::to_string(content.size()) + " bytes)", 
                   "DataManager::readFile");
#endif
        
        return content;
        
    } catch (const std::exception& e) {
        logMessage(DataManagerLogLevel::ERROR, 
                   "Exception reading file", 
                   "DataManager::readFile");
        return "";
    } catch (...) {
        logMessage(DataManagerLogLevel::CRITICAL, 
                   "Unknown exception reading file", 
                   "DataManager::readFile");
        return "";
    }
}

bool DataManager::writeFile(const std::string& filename, const std::string& content) {
    // Defense in depth: no writer may bypass a requested but unavailable key.
    if (encryptionEnabled && encryptionKey.empty()) { ++statistics.errors; return false; }
    try {
        if (!writeFileAtomically(filename, content)) {
            logMessage(DataManagerLogLevel::ERROR, "Atomic file replacement failed", "DataManager::writeFile");
            return false;
        }
        return true;
    } catch (const std::exception& e) {
        logMessage(DataManagerLogLevel::ERROR, std::string("Atomic write exception: ") + e.what(), "DataManager::writeFile");
        return false;
    }
}

std::string DataManager::extractStringValue(const std::string& json, const std::string& key) const {
    std::string searchKey = "\"" + key + "\"";
    size_t pos = json.find(searchKey);
    
    if (pos == std::string::npos) {
        return "";
    }
    
    pos = json.find(':', pos);
    if (pos == std::string::npos) {
        return "";
    }
    
    pos = json.find('"', pos + 1);
    if (pos == std::string::npos) {
        return "";
    }
    
    size_t endPos = findStringTerminator(json, pos + 1);
    if (endPos == std::string::npos) {
        return "";
    }
    
    std::string value = json.substr(pos + 1, endPos - pos - 1);
    return unescapeJsonString(value);
}

int DataManager::extractIntValue(const std::string& json, const std::string& key) const {
    std::string searchKey = "\"" + key + "\"";
    size_t pos = json.find(searchKey);
    
    if (pos == std::string::npos) {
        return 0;
    }
    
    pos = json.find(':', pos);
    if (pos == std::string::npos) {
        return 0;
    }
    
    pos++;
    while (pos < json.size() && (json[pos] == ' ' || json[pos] == '\t')) {
        pos++;
    }
    
    std::string numStr;
    while (pos < json.size() && (isdigit(json[pos]) || json[pos] == '-')) {
        numStr += json[pos];
        pos++;
    }
    
    if (numStr.empty()) {
        return 0;
    }
    
    return std::stoi(numStr);
}

double DataManager::extractDoubleValue(const std::string& json, const std::string& key) const {
    std::string searchKey = "\"" + key + "\"";
    size_t pos = json.find(searchKey);
    
    if (pos == std::string::npos) {
        return 0.0;
    }
    
    pos = json.find(':', pos);
    if (pos == std::string::npos) {
        return 0.0;
    }
    
    pos++;
    while (pos < json.size() && (json[pos] == ' ' || json[pos] == '\t')) {
        pos++;
    }
    
    std::string numStr;
    while (pos < json.size() && (isdigit(json[pos]) || json[pos] == '-' || json[pos] == '.')) {
        numStr += json[pos];
        pos++;
    }
    
    if (numStr.empty()) {
        return 0.0;
    }
    
    return std::stod(numStr);
}

std::string DataManager::escapeJsonString(const std::string& input) const {
    std::string output;
    for (char c : input) {
        switch (c) {
            case '"': output += "\\\""; break;
            case '\\': output += "\\\\"; break;
            case '\b': output += "\\b"; break;
            case '\f': output += "\\f"; break;
            case '\n': output += "\\n"; break;
            case '\r': output += "\\r"; break;
            case '\t': output += "\\t"; break;
            default: output += c; break;
        }
    }
    return output;
}

std::string DataManager::unescapeJsonString(const std::string& input) const {
    std::string output;
    for (size_t i = 0; i < input.size(); ++i) {
        if (input[i] == '\\' && i + 1 < input.size()) {
            switch (input[i + 1]) {
                case '"': output += '"'; i++; break;
                case '\\': output += '\\'; i++; break;
                case 'b': output += '\b'; i++; break;
                case 'f': output += '\f'; i++; break;
                case 'n': output += '\n'; i++; break;
                case 'r': output += '\r'; i++; break;
                case 't': output += '\t'; i++; break;
                default: output += input[i]; break;
            }
        } else {
            output += input[i];
        }
    }
    return output;
}

// ============================================================================
// LOGGING HELPER METHODS
// ============================================================================

void DataManager::logMessage(DataManagerLogLevel level, const std::string& message, 
                             const std::string& source) const {
    std::lock_guard<std::mutex> lock(logMutex);
    
    // Check if this message should be logged based on minimum level
    if (level < minimumLogLevel) {
        return;
    }
    
    // Skip if console output is disabled
    if (!consoleOutputEnabled) {
        return;
    }
    
    // Format the log message with timestamp and level
    std::ostringstream oss;
    oss << "[" << getCurrentTimestamp() << "] "
        << "[" << source << "] "
        << "[" << logLevelToString(level) << "] "
        << message;
    
    // Output to appropriate stream based on level
    if (level >= DataManagerLogLevel::ERROR) {
        std::cerr << oss.str() << std::endl;
    } else {
        std::cout << oss.str() << std::endl;
    }
}

std::string DataManager::logLevelToString(DataManagerLogLevel level) {
    switch (level) {
        case DataManagerLogLevel::VERBOSE:   return "VERBOSE";
        case DataManagerLogLevel::DEBUG:     return "DEBUG";
        case DataManagerLogLevel::INFO:      return "INFO";
        case DataManagerLogLevel::WARNING:   return "WARNING";
        case DataManagerLogLevel::ERROR:     return "ERROR";
        case DataManagerLogLevel::CRITICAL:  return "CRITICAL";
        default:                             return "UNKNOWN";
    }
}

DataManagerLogLevel DataManager::stringToLogLevel(const std::string& level) {
    if (level == "VERBOSE" || level == "verbose")   return DataManagerLogLevel::VERBOSE;
    if (level == "DEBUG" || level == "debug")       return DataManagerLogLevel::DEBUG;
    if (level == "INFO" || level == "info")         return DataManagerLogLevel::INFO;
    if (level == "WARNING" || level == "warning")   return DataManagerLogLevel::WARNING;
    if (level == "ERROR" || level == "error")       return DataManagerLogLevel::ERROR;
    if (level == "CRITICAL" || level == "critical") return DataManagerLogLevel::CRITICAL;
    return DataManagerLogLevel::INFO; // Default fallback
}

