#include "core/ConfigManager.hpp"
#include "sensor/SerialProtocolConfig.hpp"
#include <nlohmann/json.hpp>
#include <fstream>
#include <sstream>
#include <type_traits>
#include <cmath>
#include <iostream>
#include <QThread>
#include <QFile>
#include <QDir>

using json = nlohmann::json;

namespace biofeedback {

// ============================================================================
// ConfigManagerStatistics Implementation
// ============================================================================

std::string ConfigManagerStatistics::getSummary() const {
    std::ostringstream oss;
    oss << "=== ConfigManager Statistics ===\n"
        << "Loads: " << loadsSuccessful.load() << " successful, " 
        << loadsFailed.load() << " failed\n"
        << "Saves: " << savesSuccessful.load() << " successful, " 
        << savesFailed.load() << " failed\n"
        << "Values Read: " << valuesRead.load() << "\n"
        << "Values Written: " << valuesWritten.load() << "\n"
        << "Validation Errors: " << validationErrors.load() << "\n"
        << "Default Values Used: " << defaultValueUsed.load() << "\n"
        << "Retry Operations: " << retryOperations.load();
    return oss.str();
}

void ConfigManagerStatistics::reset() {
    loadsSuccessful.store(0);
    loadsFailed.store(0);
    savesSuccessful.store(0);
    savesFailed.store(0);
    valuesRead.store(0);
    valuesWritten.store(0);
    validationErrors.store(0);
    defaultValueUsed.store(0);
    retryOperations.store(0);
}

// ============================================================================
// ConfigManager Implementation
// ============================================================================

ConfigManager::ConfigManager() 
    : m_loaded(false)
    , m_minLogLevel(ConfigManagerLogLevel::INFO)
    , m_consoleOutputEnabled(true) {
    logMessage(ConfigManagerLogLevel::DEBUG, "ConfigManager constructed", "ConfigManager");
}

ConfigManager::~ConfigManager() {
    logMessage(ConfigManagerLogLevel::DEBUG, "ConfigManager destructed", "ConfigManager");
}

bool ConfigManager::load(const std::string& path, bool validate) {
    QMutexLocker locker(&m_mutex);
    
    logMessage(ConfigManagerLogLevel::INFO, 
               QString("Loading configuration from: %1").arg(QString::fromStdString(path)).toStdString(), 
               "load");
    
    int retryCount = 0;
    while (retryCount < MAX_RETRY_COUNT) {
        try {
            std::ifstream file(path);
            if (!file.is_open()) {
                logMessage(ConfigManagerLogLevel::WARNING, 
                          QString("Could not open config file: %1").arg(QString::fromStdString(path)).toStdString(),
                          "load");
                m_statistics.loadsFailed.fetch_add(1);
                
                if (retryCount < MAX_RETRY_COUNT - 1) {
                    retryCount++;
                    m_statistics.retryOperations.fetch_add(1);
                    logMessage(ConfigManagerLogLevel::DEBUG,
                              QString("Retry %1/%2").arg(retryCount).arg(MAX_RETRY_COUNT).toStdString(),
                              "load");
                    QThread::msleep(RETRY_DELAY_MS);
                    continue;
                }
                return false;
            }
            
            json j;
            file >> j;
            file.close();
            if (!j.is_object()) {
                logMessage(ConfigManagerLogLevel::ERROR, "Configuration must be a JSON object", "load");
                m_statistics.loadsFailed.fetch_add(1);
                return false;
            }
            
            // Stage a complete replacement under the existing mutex. Keep
            // the prior snapshot until flattening and validation succeed.
            decltype(m_config) previous;
            previous.swap(m_config);
            try {
                for (auto& [key, value] : j.items()) {
                    flattenJson("", key, value);
                }
                if (validate && !validateConfiguration()) {
                    logMessage(ConfigManagerLogLevel::ERROR,
                               "Configuration validation failed", "load");
                    m_statistics.validationErrors.fetch_add(1);
                    m_statistics.loadsFailed.fetch_add(1);
                    m_config.swap(previous);
                    return false;
                }
                logMessage(ConfigManagerLogLevel::INFO,
                           QString("Configuration loaded successfully (%1 keys)").arg(m_config.size()).toStdString(),
                           "load");
            } catch (...) {
                m_config.swap(previous);
                throw;
            }
            m_loaded = true;
            m_statistics.loadsSuccessful.fetch_add(1);
            return true;
        }
        catch (const json::parse_error& e) {
            logMessage(ConfigManagerLogLevel::ERROR,
                      QString("JSON parse error: %1").arg(e.what()).toStdString(),
                      "load");
            m_statistics.loadsFailed.fetch_add(1);
            return false;
        }
        catch (const std::exception& e) {
            logMessage(ConfigManagerLogLevel::ERROR,
                      QString("Exception during load: %1").arg(e.what()).toStdString(),
                      "load");
            m_statistics.loadsFailed.fetch_add(1);
            
            if (retryCount < MAX_RETRY_COUNT - 1) {
                retryCount++;
                m_statistics.retryOperations.fetch_add(1);
                QThread::msleep(RETRY_DELAY_MS);
                continue;
            }
            return false;
        }
        catch (...) {
            logMessage(ConfigManagerLogLevel::CRITICAL,
                      "Unknown exception during config load",
                      "load");
            m_statistics.loadsFailed.fetch_add(1);
            return false;
        }
    }
    
    return false;
}

void ConfigManager::flattenJson(const std::string& prefix, 
                                 const std::string& key, 
                                 const json& value) {
    std::string fullKey = prefix.empty() ? key : prefix + "." + key;
    
    // Check max config size
    if (m_config.size() >= MAX_CONFIG_SIZE) {
        logMessage(ConfigManagerLogLevel::WARNING,
                  QString("Maximum config size reached (%1), ignoring key: %2")
                      .arg(MAX_CONFIG_SIZE).arg(QString::fromStdString(fullKey)).toStdString(),
                  "flattenJson");
        return;
    }
    
    if (value.is_object()) {
        for (auto& [k, v] : value.items()) {
            flattenJson(fullKey, k, v);
        }
    } else if (value.is_string()) {
        m_config[fullKey] = value.get<std::string>();
    } else if (value.is_number_integer()) {
        m_config[fullKey] = value.get<int>();
    } else if (value.is_number_float()) {
        m_config[fullKey] = value.get<double>();
    } else if (value.is_boolean()) {
        m_config[fullKey] = value.get<bool>();
    } else if (value.is_null()) {
        logMessage(ConfigManagerLogLevel::VERBOSE,
                  QString("Null value for key: %1").arg(QString::fromStdString(fullKey)).toStdString(),
                  "flattenJson");
    }
}

bool ConfigManager::save(const std::string& path, bool backup) const {
    QMutexLocker locker(&m_mutex);
    
    logMessage(ConfigManagerLogLevel::INFO,
              QString("Saving configuration to: %1").arg(QString::fromStdString(path)).toStdString(),
              "save");
    
    int retryCount = 0;
    while (retryCount < MAX_RETRY_COUNT) {
        try {
            // Create backup if requested and file exists
            if (backup && QFile::exists(QString::fromStdString(path))) {
                if (!createBackup(path)) {
                    logMessage(ConfigManagerLogLevel::WARNING,
                              "Failed to create backup, proceeding with save",
                              "save");
                }
            }
            
            json j;
            
            // Reconstruct nested structure from flat keys
            for (const auto& [key, value] : m_config) {
                setNestedValue(j, key, value);
            }
            
            // Complete serialization before opening the destination in truncate mode.
            const auto payload = j.dump(4);
            std::ofstream file(path);
            if (!file.is_open()) {
                logMessage(ConfigManagerLogLevel::ERROR,
                          QString("Could not open file for writing: %1").arg(QString::fromStdString(path)).toStdString(),
                          "save");
                m_statistics.savesFailed.fetch_add(1);
                
                if (retryCount < MAX_RETRY_COUNT - 1) {
                    retryCount++;
                    m_statistics.retryOperations.fetch_add(1);
                    QThread::msleep(RETRY_DELAY_MS);
                    continue;
                }
                return false;
            }
            
            file << payload;
            file.close();
            
            if (!file.good()) {
                logMessage(ConfigManagerLogLevel::ERROR,
                          "Error writing to config file",
                          "save");
                m_statistics.savesFailed.fetch_add(1);
                return false;
            }
            
            m_statistics.savesSuccessful.fetch_add(1);
            logMessage(ConfigManagerLogLevel::INFO,
                      "Configuration saved successfully",
                      "save");
            return true;
        }
        catch (const std::exception& e) {
            logMessage(ConfigManagerLogLevel::ERROR,
                      QString("Exception during save: %1").arg(e.what()).toStdString(),
                      "save");
            m_statistics.savesFailed.fetch_add(1);
            
            if (retryCount < MAX_RETRY_COUNT - 1) {
                retryCount++;
                m_statistics.retryOperations.fetch_add(1);
                QThread::msleep(RETRY_DELAY_MS);
                continue;
            }
            return false;
        }
        catch (...) {
            logMessage(ConfigManagerLogLevel::CRITICAL,
                      "Unknown exception during config save",
                      "save");
            m_statistics.savesFailed.fetch_add(1);
            return false;
        }
    }
    
    return false;
}

bool ConfigManager::createBackup(const std::string& path) const {
    try {
        QString sourcePath = QString::fromStdString(path);
        QFileInfo fileInfo(sourcePath);
        
        if (!fileInfo.exists()) {
            return false;
        }
        
        QString backupPath = sourcePath + ".backup." + 
                            QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss");
        
        if (QFile::copy(sourcePath, backupPath)) {
            logMessage(ConfigManagerLogLevel::VERBOSE,
                      QString("Backup created: %1").arg(backupPath).toStdString(),
                      "createBackup");
            return true;
        } else {
            logMessage(ConfigManagerLogLevel::WARNING,
                      QString("Failed to create backup: %1").arg(backupPath).toStdString(),
                      "createBackup");
            return false;
        }
    }
    catch (const std::exception& e) {
        logMessage(ConfigManagerLogLevel::ERROR,
                  QString("Exception creating backup: %1").arg(e.what()).toStdString(),
                  "createBackup");
        return false;
    }
    catch (...) {
        logMessage(ConfigManagerLogLevel::ERROR,
                  "Unknown exception creating backup",
                  "createBackup");
        return false;
    }
}

bool ConfigManager::validateConfiguration() const {
    // load() calls this while holding m_mutex. Use m_config directly here:
    // public getters acquire the same non-recursive mutex and would deadlock.
    bool valid = true;
    const std::vector<std::string> requiredKeys = {
        "serial.port", "serial.baud_rate", "data.base_path",
        "storage.patient_backend", "encryption.enabled"
    };

    for (const auto& key : requiredKeys) {
        if (m_config.find(key) == m_config.end()) {
            logMessage(ConfigManagerLogLevel::WARNING,
                       QString("Missing required config key: %1")
                           .arg(QString::fromStdString(key)).toStdString(),
                       "validateConfiguration");
            valid = false;
        }
    }

    const auto numericValue = [this](const std::string& key, double fallback) {
        const auto it = m_config.find(key);
        if (it == m_config.end()) return fallback;
        if (const auto* value = std::get_if<int>(&it->second))
            return static_cast<double>(*value);
        if (const auto* value = std::get_if<double>(&it->second))
            return *value;
        return fallback;
    };

    const auto stringValue = [this](const std::string& key, const std::string& fallback) {
        const auto it = m_config.find(key);
        if (it == m_config.end()) return fallback;
        if (const auto* value = std::get_if<std::string>(&it->second)) return *value;
        return fallback;
    };
    const auto boolValue = [this](const std::string& key, bool fallback) {
        const auto it = m_config.find(key);
        if (it == m_config.end()) return fallback;
        if (const auto* value = std::get_if<bool>(&it->second)) return *value;
        return fallback;
    };

    const std::string patientBackend = stringValue("storage.patient_backend", "");
    if (patientBackend != "files" && patientBackend != "mariadb") {
        logMessage(ConfigManagerLogLevel::ERROR,
                   "storage.patient_backend must be either files or mariadb",
                   "validateConfiguration");
        valid = false;
    }
    if (patientBackend == "mariadb") {
        const std::string host = stringValue("storage.mariadb.host", "");
        const std::string database = stringValue("storage.mariadb.database", "");
        const std::string username = stringValue("storage.mariadb.username", "");
        const std::string passwordEnv = stringValue("storage.mariadb.password_env", "");
        const double port = numericValue("storage.mariadb.port", 0);
        if (host.empty() || database.empty() || username.empty() || passwordEnv.empty() ||
            !std::isfinite(port) || port < 1 || port > 65535 || std::floor(port) != port) {
            logMessage(ConfigManagerLogLevel::ERROR,
                       "MariaDB backend requires host, valid port, database, username and password_env",
                       "validateConfiguration");
            valid = false;
        }
    }

    const auto profileIt = m_config.find("deployment.profile");
    const std::string deploymentProfile = stringValue("deployment.profile", "development");
    if (profileIt != m_config.end() && std::get_if<std::string>(&profileIt->second) == nullptr) {
        logMessage(ConfigManagerLogLevel::ERROR,
                   "deployment.profile must be a string",
                   "validateConfiguration");
        valid = false;
    }
    if (deploymentProfile != "development" && deploymentProfile != "production") {
        logMessage(ConfigManagerLogLevel::ERROR,
                   "deployment.profile must be development or production",
                   "validateConfiguration");
        valid = false;
    }
    if (deploymentProfile == "production") {
        if (!boolValue("encryption.enabled", false)) {
            logMessage(ConfigManagerLogLevel::ERROR,
                       "Production profile requires encryption.enabled=true",
                       "validateConfiguration");
            valid = false;
        }
        if (!boolValue("medical.require_authentication", false)) {
            logMessage(ConfigManagerLogLevel::ERROR,
                       "Production profile requires medical.require_authentication=true",
                       "validateConfiguration");
            valid = false;
        }
        if (stringValue("encryption.algorithm", "") != "AES-256-GCM") {
            logMessage(ConfigManagerLogLevel::ERROR,
                       "Production profile requires AES-256-GCM",
                       "validateConfiguration");
            valid = false;
        }
        if (stringValue("encryption.key_derivation", "") !=
            "SHA-256 key normalization (32+ byte external secret)") {
            logMessage(ConfigManagerLogLevel::ERROR,
                       "Production profile requires the configured SHA-256 external-secret key normalization",
                       "validateConfiguration");
            valid = false;
        }
    }

    const double baudRate = numericValue("serial.baud_rate", 0.0);
    if (!std::isfinite(baudRate) || baudRate <= 0.0 || baudRate > 1000000.0) {
        logMessage(ConfigManagerLogLevel::ERROR,
                   QString("Invalid baud_rate: %1").arg(baudRate).toStdString(),
                   "validateConfiguration");
        valid = false;
    }

    const double sensitivity = numericValue("games.biofeedback_sensitivity", 1.0);
    if (!std::isfinite(sensitivity) || sensitivity < 0.1 || sensitivity > 10.0) {
        logMessage(ConfigManagerLogLevel::WARNING,
                   QString("Biofeedback sensitivity out of recommended range: %1")
                       .arg(sensitivity).toStdString(),
                   "validateConfiguration");
    }

    const auto portIt = m_config.find("serial.port");
    if (portIt != m_config.end()) {
        const auto* port = std::get_if<std::string>(&portIt->second);
        if (!port || port->empty()) {
            logMessage(ConfigManagerLogLevel::ERROR,
                       "serial.port must be a non-empty string",
                       "validateConfiguration");
            valid = false;
        }
    }
    return valid;
}

bool ConfigManager::validateValue(const std::string& key,
                                  std::optional<double> minValue,
                                  std::optional<double> maxValue) const {
    QMutexLocker locker(&m_mutex);
    
    auto it = m_config.find(key);
    if (it == m_config.end()) {
        logMessage(ConfigManagerLogLevel::VERBOSE,
                  QString("Key not found for validation: %1").arg(QString::fromStdString(key)).toStdString(),
                  "validateValue");
        return false;
    }
    
    double value = 0.0;
    if (auto* val = std::get_if<int>(&it->second)) {
        value = static_cast<double>(*val);
    } else if (auto* val = std::get_if<double>(&it->second)) {
        value = *val;
    } else {
        // Non-numeric value, range validation not applicable
        return true;
    }
    
    if (minValue.has_value() && value < minValue.value()) {
        logMessage(ConfigManagerLogLevel::WARNING,
                  QString("Value %1 for key %2 is below minimum %3")
                      .arg(value).arg(QString::fromStdString(key)).arg(minValue.value()).toStdString(),
                  "validateValue");
        m_statistics.validationErrors.fetch_add(1);
        return false;
    }
    
    if (maxValue.has_value() && value > maxValue.value()) {
        logMessage(ConfigManagerLogLevel::WARNING,
                  QString("Value %1 for key %2 is above maximum %3")
                      .arg(value).arg(QString::fromStdString(key)).arg(maxValue.value()).toStdString(),
                  "validateValue");
        m_statistics.validationErrors.fetch_add(1);
        return false;
    }
    
    return true;
}

void ConfigManager::setDefaults() {
    QMutexLocker locker(&m_mutex);
    
    logMessage(ConfigManagerLogLevel::INFO, "Setting default configuration values", "setDefaults");
    
    m_config.clear();
    
    // Serial settings
    m_config["serial.port"] = std::string("/dev/ttyUSB0");
    m_config["serial.baud_rate"] = sensor::protocol::DefaultBaudRate;
    m_config["serial.timeout_ms"] = sensor::protocol::DefaultTimeoutMs;
    m_config["serial.retry_count"] = 3;
    
    // Data settings
    m_config["storage.patient_backend"] = std::string("files");
    m_config["storage.mariadb.host"] = std::string("127.0.0.1");
    m_config["storage.mariadb.port"] = 3306;
    m_config["storage.mariadb.database"] = std::string("biofeedback");
    m_config["storage.mariadb.username"] = std::string("biofeedback_app");
    m_config["storage.mariadb.password_env"] = std::string("BIOFEEDBACK_MARIADB_PASSWORD");
    m_config["storage.mariadb.tls"] = true;
    m_config["storage.mariadb.connect_timeout_seconds"] = 5;

    m_config["data.base_path"] = std::string("./data/patients");
    m_config["data.backup_enabled"] = true;
    m_config["data.backup_interval_hours"] = 24;
    m_config["data.max_backups"] = 7;
    
    // Encryption settings
    m_config["encryption.enabled"] = false; // Development default; production must explicitly provision encryption.
    m_config["encryption.algorithm"] = std::string("AES-256-GCM");
    m_config["encryption.key_derivation"] = std::string("SHA-256 key normalization (32+ byte external secret)");
    
    // UI settings
    m_config["ui.theme"] = std::string("default");
    m_config["ui.language"] = std::string("pl");
    m_config["ui.font_size"] = 12;
    m_config["ui.graph_update_interval_ms"] = 100;
    m_config["ui.graph_samples_visible"] = 300;
    
    // Sensor settings
    m_config["sensor.type"] = std::string("HX711");
    m_config["sensor.sample_rate_hz"] = static_cast<int>(sensor::protocol::DefaultSampleRateHz);
    m_config["sensor.gain"] = static_cast<int>(sensor::protocol::Hx711Gain);
    m_config["sensor.calibration_enabled"] = false;
    m_config["sensor.calibration_profile"] = std::string("calibration/hx711.json");
    m_config["sensor.raw_polarity"] = -1;
    m_config["sensor.zero_threshold"] = 0.5;

    // Device transport defaults for measurement hardware
    m_config["devices.pico.transport"] = std::string("serial");
    m_config["devices.pico.baud_rate"] = sensor::protocol::DefaultControlBaudRate;
    m_config["devices.pico.uart_tx_pin"] = static_cast<int>(sensor::protocol::PicoUartTxPin);
    m_config["devices.pico.uart_rx_pin"] = static_cast<int>(sensor::protocol::PicoUartRxPin);
    m_config["devices.pico.protocol"] = std::string("biofeedback-control");
    m_config["devices.pico.protocol_version"] = static_cast<int>(sensor::protocol::ControlProtocolVersion);
    m_config["devices.arduino_nano.transport"] = std::string("serial");
    m_config["devices.arduino_nano.baud_rate"] = sensor::protocol::DefaultBaudRate;
    m_config["devices.arduino_nano.hx711_data_pin"] = static_cast<int>(sensor::protocol::NanoHx711DataPin);
    m_config["devices.arduino_nano.hx711_clock_pin"] = static_cast<int>(sensor::protocol::NanoHx711ClockPin);
    m_config["devices.arduino_nano.protocol"] = std::string("hx711-frame-v1");
    
    // Logging settings
    m_config["logging.level"] = std::string("INFO");
    m_config["logging.file"] = std::string("./logs/biofeedback.log");
    m_config["logging.max_size_mb"] = 10;
    m_config["logging.rotate_count"] = 5;
    m_config["logging.console_output"] = false;
    m_config["logging.diagnostics_enabled"] = false;
    
    // Games settings
    m_config["games.difficulty_default"] = std::string("medium");
    m_config["games.biofeedback_sensitivity"] = 1.0;
    m_config["games.session_duration_minutes"] = 15;
    
    // Medical settings
    m_config["deployment.profile"] = std::string("development");
    m_config["medical.require_authentication"] = true;
    m_config["medical.audit_log_enabled"] = true;
    m_config["medical.data_retention_days"] = 2555;
    m_config["medical.export_format"] = std::string("JSON");
    
    m_loaded = true;
    
    logMessage(ConfigManagerLogLevel::INFO,
              QString("Default configuration set (%1 keys)").arg(m_config.size()).toStdString(),
              "setDefaults");
}

std::string ConfigManager::getString(const std::string& key, 
                                      const std::string& defaultValue) const {
    QMutexLocker locker(&m_mutex);
    m_statistics.valuesRead.fetch_add(1);
    
    auto it = m_config.find(key);
    if (it != m_config.end()) {
        if (auto* val = std::get_if<std::string>(&it->second)) {
            logMessage(ConfigManagerLogLevel::VERBOSE,
                      QString("Get string '%1' = '%2'").arg(QString::fromStdString(key)).arg(QString::fromStdString(*val)).toStdString(),
                      "getString");
            return *val;
        }
    }
    
    m_statistics.defaultValueUsed.fetch_add(1);
    logMessage(ConfigManagerLogLevel::VERBOSE,
              QString("Get string '%1' using default: '%2'").arg(QString::fromStdString(key)).arg(QString::fromStdString(defaultValue)).toStdString(),
              "getString");
    return defaultValue;
}

int ConfigManager::getInt(const std::string& key, int defaultValue) const {
    QMutexLocker locker(&m_mutex);
    m_statistics.valuesRead.fetch_add(1);
    
    auto it = m_config.find(key);
    if (it != m_config.end()) {
        if (auto* val = std::get_if<int>(&it->second)) {
            logMessage(ConfigManagerLogLevel::VERBOSE,
                      QString("Get int '%1' = %2").arg(QString::fromStdString(key)).arg(*val).toStdString(),
                      "getInt");
            return *val;
        }
    }
    
    m_statistics.defaultValueUsed.fetch_add(1);
    logMessage(ConfigManagerLogLevel::VERBOSE,
              QString("Get int '%1' using default: %2").arg(QString::fromStdString(key)).arg(defaultValue).toStdString(),
              "getInt");
    return defaultValue;
}

double ConfigManager::getDouble(const std::string& key, double defaultValue) const {
    QMutexLocker locker(&m_mutex);
    m_statistics.valuesRead.fetch_add(1);
    
    auto it = m_config.find(key);
    if (it != m_config.end()) {
        if (auto* val = std::get_if<double>(&it->second)) {
            logMessage(ConfigManagerLogLevel::VERBOSE,
                      QString("Get double '%1' = %2").arg(QString::fromStdString(key)).arg(*val).toStdString(),
                      "getDouble");
            return *val;
        }
        if (auto* val = std::get_if<int>(&it->second)) {
            double result = static_cast<double>(*val);
            logMessage(ConfigManagerLogLevel::VERBOSE,
                      QString("Get double '%1' = %2 (converted from int)").arg(QString::fromStdString(key)).arg(result).toStdString(),
                      "getDouble");
            return result;
        }
    }
    
    m_statistics.defaultValueUsed.fetch_add(1);
    logMessage(ConfigManagerLogLevel::VERBOSE,
              QString("Get double '%1' using default: %2").arg(QString::fromStdString(key)).arg(defaultValue).toStdString(),
              "getDouble");
    return defaultValue;
}

bool ConfigManager::getBool(const std::string& key, bool defaultValue) const {
    QMutexLocker locker(&m_mutex);
    m_statistics.valuesRead.fetch_add(1);
    
    auto it = m_config.find(key);
    if (it != m_config.end()) {
        if (auto* val = std::get_if<bool>(&it->second)) {
            logMessage(ConfigManagerLogLevel::VERBOSE,
                      QString("Get bool '%1' = %2").arg(QString::fromStdString(key)).arg(*val ? "true" : "false").toStdString(),
                      "getBool");
            return *val;
        }
    }
    
    m_statistics.defaultValueUsed.fetch_add(1);
    logMessage(ConfigManagerLogLevel::VERBOSE,
              QString("Get bool '%1' using default: %2").arg(QString::fromStdString(key)).arg(defaultValue ? "true" : "false").toStdString(),
              "getBool");
    return defaultValue;
}

void ConfigManager::setValue(const std::string& key, const ConfigValue& value) {
    QMutexLocker locker(&m_mutex);
    
    // Check max config size
    if (m_config.size() >= MAX_CONFIG_SIZE && m_config.find(key) == m_config.end()) {
        logMessage(ConfigManagerLogLevel::WARNING,
                  QString("Maximum config size reached, cannot add key: %1")
                      .arg(QString::fromStdString(key)).toStdString(),
                  "setValue");
        return;
    }
    
    m_config[key] = value;
    m_statistics.valuesWritten.fetch_add(1);
    
    const std::string displayValue = std::visit([](const auto& item) -> std::string {
        using ValueType = std::decay_t<decltype(item)>;
        if constexpr (std::is_same_v<ValueType, std::string>) {
            return item;
        } else if constexpr (std::is_same_v<ValueType, bool>) {
            return item ? "true" : "false";
        } else {
            return std::to_string(item);
        }
    }, value);
    logMessage(ConfigManagerLogLevel::VERBOSE,
              QString("Set '%1' = %2").arg(QString::fromStdString(key))
                  .arg(QString::fromStdString(displayValue)).toStdString(),
              "setValue");
}

bool ConfigManager::hasKey(const std::string& key) const {
    QMutexLocker locker(&m_mutex);
    return m_config.find(key) != m_config.end();
}

std::string ConfigManager::getDataPath() const {
    return getString("data.base_path", "./data/patients");
}

std::string ConfigManager::getSerialPort() const {
    return getString("serial.port", "/dev/ttyUSB0");
}

bool ConfigManager::isEncryptionEnabled() const {
    return getBool("encryption.enabled", false);
}

void ConfigManager::setMinimumLogLevel(ConfigManagerLogLevel level) {
    QMutexLocker locker(&m_mutex);
    m_minLogLevel = level;
    logMessage(ConfigManagerLogLevel::INFO,
              QString("Minimum log level set to: %1").arg(QString::fromStdString(logLevelToString(level))).toStdString(),
              "setMinimumLogLevel");
}

ConfigManagerLogLevel ConfigManager::getMinimumLogLevel() const {
    QMutexLocker locker(&m_mutex);
    return m_minLogLevel;
}

void ConfigManager::setConsoleOutputEnabled(bool enabled) {
    QMutexLocker locker(&m_mutex);
    m_consoleOutputEnabled = enabled;
    logMessage(ConfigManagerLogLevel::INFO,
              QString("Console output %1").arg(enabled ? QStringLiteral("enabled") : QStringLiteral("disabled")).toStdString(),
              "setConsoleOutputEnabled");
}

bool ConfigManager::isConsoleOutputEnabled() const {
    QMutexLocker locker(&m_mutex);
    return m_consoleOutputEnabled;
}

ConfigManagerStatistics ConfigManager::getStatistics() const {
    QMutexLocker locker(&m_mutex);
    return m_statistics;
}

void ConfigManager::resetStatistics() {
    QMutexLocker locker(&m_mutex);
    m_statistics.reset();
    logMessage(ConfigManagerLogLevel::INFO, "Statistics reset", "resetStatistics");
}

std::string ConfigManager::getStatisticsSummary() const {
    QMutexLocker locker(&m_mutex);
    return m_statistics.getSummary();
}

void ConfigManager::logMessage(ConfigManagerLogLevel level, const std::string& message, const std::string& source) const {
    if (level < m_minLogLevel) {
        return;
    }
    
    QString timestamp = QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss.zzz");
    QString threadId = QString::number(reinterpret_cast<quintptr>(QThread::currentThreadId()));
    
    QString logLine = QString("[%1] [%2] [%3:%4] %5")
        .arg(timestamp)
        .arg(QString::fromStdString(logLevelToString(level)))
        .arg(QString::fromStdString(source))
        .arg(threadId)
        .arg(QString::fromStdString(message));
    
    if (m_consoleOutputEnabled) {
        if (level >= ConfigManagerLogLevel::ERROR) {
            std::cerr << logLine.toStdString() << std::endl;
        } else {
            std::cout << logLine.toStdString() << std::endl;
        }
    }
    
    // Could also write to a log file here if needed
}

std::string ConfigManager::logLevelToString(ConfigManagerLogLevel level) const {
    switch (level) {
        case ConfigManagerLogLevel::VERBOSE: return "VERBOSE";
        case ConfigManagerLogLevel::DEBUG:   return "DEBUG";
        case ConfigManagerLogLevel::INFO:    return "INFO";
        case ConfigManagerLogLevel::WARNING: return "WARNING";
        case ConfigManagerLogLevel::ERROR:   return "ERROR";
        case ConfigManagerLogLevel::CRITICAL: return "CRITICAL";
        default: return "UNKNOWN";
    }
}

std::vector<std::string> ConfigManager::parseKey(const std::string& key) const {
    std::vector<std::string> parts;
    std::stringstream ss(key);
    std::string part;
    
    while (std::getline(ss, part, '.')) {
        parts.push_back(part);
    }
    
    return parts;
}

void ConfigManager::setNestedValue(json& j, const std::string& key, 
                                    const ConfigValue& value) const {
    auto parts = parseKey(key);
    json* current = &j;
    
    for (size_t i = 0; i < parts.size() - 1; ++i) {
        if (!current->contains(parts[i])) {
            (*current)[parts[i]] = json::object();
        }
        current = &(*current)[parts[i]];
    }
    
    const std::string& lastKey = parts.back();
    std::visit([current, &lastKey](auto&& arg) {
        (*current)[lastKey] = arg;
    }, value);
}

} // namespace biofeedback
