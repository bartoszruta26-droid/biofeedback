#include "core/ConfigManager.hpp"
#include "sensor/SerialProtocolConfig.hpp"

#include <QCoreApplication>
#include <QTemporaryDir>

#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    QTemporaryDir directory;
    assert(directory.isValid());

    const std::string path = directory.filePath("biofeedback-config.json").toStdString();

    biofeedback::ConfigManager writer;
    writer.setDefaults();
    assert(writer.save(path, false));

    // A JSON encoding failure must not truncate an already saved file.
    const std::string snapshotPath = directory.filePath("save-snapshot.json").toStdString();
    const auto readSnapshot = [&]() {
        std::ifstream in(snapshotPath, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    };
    writer.setValue("custom.label", std::string("fixture-original"));
    assert(writer.save(snapshotPath, false));
    const auto original = readSnapshot();
    assert(!original.empty());
    writer.setValue("custom.label", std::string(1, static_cast<char>(0xff)));
    assert(!writer.save(snapshotPath, false));
    assert(readSnapshot() == original);
    writer.setValue("custom.label", std::string("fixture-recovered"));
    assert(writer.save(snapshotPath, false));
    assert(readSnapshot().find("fixture-recovered") != std::string::npos);

    biofeedback::ConfigManager reader;
    assert(reader.load(path, true));
    assert(reader.getInt("serial.baud_rate", 0) == sensor::protocol::DefaultBaudRate);
    assert(reader.getString("serial.port").size() > 0);
    assert(!reader.isEncryptionEnabled());
    assert(reader.getString("encryption.algorithm") == "AES-256-GCM");
    assert(reader.getString("encryption.key_derivation") == "SHA-256 key normalization (32+ byte external secret)");
    assert(reader.getString("deployment.profile") == "development");
    assert(reader.getString("storage.patient_backend") == "files");
    assert(reader.getString("storage.mariadb.host") == "127.0.0.1");
    assert(reader.getInt("storage.mariadb.port", 0) == 3306);
    reader.setValue("storage.patient_backend", std::string("mariadb"));
    assert(reader.save(path, false));
    biofeedback::ConfigManager mariadbConfig;
    assert(mariadbConfig.load(path, true));
    assert(mariadbConfig.getString("storage.patient_backend") == "mariadb");
    reader.setValue("storage.mariadb.port", 3306.5);
    assert(reader.save(path, false));
    biofeedback::ConfigManager fractionalPort;
    assert(!fractionalPort.load(path, true));
    reader.setValue("storage.mariadb.port", 3306);
    reader.setValue("storage.patient_backend", std::string("invalid"));
    assert(reader.save(path, false));
    biofeedback::ConfigManager invalidStorage;
    assert(!invalidStorage.load(path, true));
    reader.setValue("storage.patient_backend", std::string("files"));
    assert(reader.save(path, false));
    assert(reader.load(path, true));
    assert(reader.getBool("medical.require_authentication", false));
    assert(reader.getInt("devices.pico.baud_rate", 0) == sensor::protocol::DefaultControlBaudRate);
    assert(reader.getInt("devices.pico.uart_tx_pin", -1) == sensor::protocol::PicoUartTxPin);
    assert(reader.getInt("devices.pico.uart_rx_pin", -1) == sensor::protocol::PicoUartRxPin);
    assert(reader.getInt("devices.pico.protocol_version", 0) == sensor::protocol::ControlProtocolVersion);
    assert(!reader.getBool("logging.console_output", true));
    assert(!reader.getBool("logging.diagnostics_enabled", true));
    assert(reader.getInt("encryption.iterations", -1) == -1);
    assert(reader.getInt("sensor.sample_rate_hz", 0) == static_cast<int>(sensor::protocol::DefaultSampleRateHz));
    reader.setValue("deployment.profile", std::string("production"));
    assert(reader.save(path, false));
    biofeedback::ConfigManager production;
    assert(!production.load(path, true)); // production must fail closed without encryption

    reader.setValue("deployment.profile", std::string("produciton"));
    assert(reader.save(path, false));
    biofeedback::ConfigManager invalidProfile;
    assert(!invalidProfile.load(path, true));

    reader.setValue("deployment.profile", std::string("development"));
    reader.setValue("custom.label", std::string("calibration station"));
    assert(reader.save(path, false));

    biofeedback::ConfigManager reloaded;
    assert(reloaded.load(path, true));
    assert(reloaded.getString("custom.label") == "calibration station");
    assert(reloaded.getStatistics().loadsSuccessful.load() == 1);

    // Each successful load is a complete snapshot, not an overlay.
    const std::string replacement = directory.filePath("replacement.json").toStdString();
    const auto writeFixture = [&](const char* json) {
        std::ofstream out(replacement);
        out << json;
        out.close();
        assert(out.good());
    };
    writeFixture(R"({"serial":{"port":"fixture-port","baud_rate":9600},"data":{"base_path":"fixture"},"storage":{"patient_backend":"files"},"encryption":{"enabled":false}})");
    assert(reloaded.load(replacement, true));
    assert(!reloaded.hasKey("custom.label"));
    assert(reloaded.getString("serial.port") == "fixture-port");
    assert(reloaded.getStatistics().loadsSuccessful.load() == 2);

    // Rejected input must leave the last accepted snapshot intact.
    writeFixture(R"({"serial":{"port":"rejected-port","baud_rate":0},"data":{"base_path":"fixture"},"storage":{"patient_backend":"files"},"encryption":{"enabled":false}})");
    assert(!reloaded.load(replacement, true));
    assert(reloaded.getString("serial.port") == "fixture-port");
    assert(reloaded.getInt("serial.baud_rate", 0) == 9600);
    writeFixture(R"({"serial":{"port":"incomplete"}})");
    assert(!reloaded.load(replacement, true));
    assert(reloaded.getString("serial.port") == "fixture-port");
    assert(reloaded.getInt("serial.baud_rate", 0) == 9600);
    writeFixture("{ invalid");
    assert(!reloaded.load(replacement, true));
    assert(reloaded.getString("serial.port") == "fixture-port");
    assert(reloaded.getStatistics().loadsSuccessful.load() == 2);
    assert(reloaded.getStatistics().loadsFailed.load() == 3);
    assert(reloaded.getStatistics().validationErrors.load() == 2);

    // A corrected file can still replace the last snapshot after failures.
    writeFixture(R"({"serial":{"port":"recovery-fixture-port","baud_rate":9600},"data":{"base_path":"fixture"},"storage":{"patient_backend":"files"},"encryption":{"enabled":false}})");
    assert(reloaded.load(replacement, true));
    assert(reloaded.getString("serial.port") == "recovery-fixture-port");
    assert(!reloaded.hasKey("custom.label"));
    assert(reloaded.getStatistics().loadsSuccessful.load() == 3);
    assert(reloaded.getStatistics().loadsFailed.load() == 3);
    assert(reloaded.getStatistics().validationErrors.load() == 2);

    // Non-object roots are structural errors, independent of field validation.
    for (bool validate : {false, true}) {
        for (const auto* nonObject : {"[]", "[1]", "null", R"("fixture")", "0", "1.25", "true", "false"}) {
            writeFixture(nonObject);
            assert(!reloaded.load(replacement, validate));
            assert(reloaded.getString("serial.port") == "recovery-fixture-port");
            assert(reloaded.getInt("serial.baud_rate", 0) == 9600);
            assert(!reloaded.hasKey("custom.label"));
        }
    }
    assert(reloaded.getStatistics().loadsFailed.load() == 19);
    assert(reloaded.getStatistics().loadsSuccessful.load() == 3);
    assert(reloaded.getStatistics().validationErrors.load() == 2);

    writeFixture(R"({"custom":{"label":"fixture-recovered"}})");
    assert(reloaded.load(replacement, false));
    assert(reloaded.getString("custom.label") == "fixture-recovered");

    std::cout << "config_manager_regression: PASS\n";
    return 0;
}
