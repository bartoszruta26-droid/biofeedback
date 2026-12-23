// Standalone regression: compile with src/sensor/CalibrationProfile.cpp,
// include/ and nlohmann/json.hpp, then pass a fresh temporary directory.
#include "sensor/CalibrationProfile.hpp"

#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>

namespace {
std::string readBytes(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    assert(in);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}
}

int main(int argc, char** argv) {
    assert(argc == 2);
    const auto directory = std::filesystem::path(argv[1]);
    assert(std::filesystem::is_directory(directory));
    const auto path = directory / "fixture-calibration.json";
    const auto temporary = std::filesystem::path(path.string() + ".tmp");
    assert(!std::filesystem::exists(path));
    assert(!std::filesystem::exists(temporary));

    sensor::CalibrationProfile profile;
    profile.deviceId = "synthetic-device";
    profile.firmwareVersion = "1.2.1";
    profile.zeroOffsetRaw = 100000.0;
    profile.scaleFactor = 9.81 / 23357.0;
    profile.referenceValue = 9.81;
    profile.referenceRaw = 123357;
    profile.sampleCount = 21;
    profile.createdAtUtc = "2026-11-07T00:00:00Z";
    std::string error;
    assert(sensor::CalibrationProfileStore::save(path.string(), profile, &error));
    const auto previous = readBytes(path);
    const auto stillCommitted = [&] {
        assert(readBytes(path) == previous);
        const auto loaded = sensor::CalibrationProfileStore::load(path.string(), profile.deviceId, &error);
        assert(loaded && error.empty());
        assert(loaded->firmwareVersion == profile.firmwareVersion);
        assert(loaded->zeroOffsetRaw == profile.zeroOffsetRaw);
        assert(loaded->scaleFactor == profile.scaleFactor);
        assert(loaded->sampleCount == profile.sampleCount);
        assert(loaded->schemaVersion == sensor::CalibrationProfile::CurrentSchemaVersion);
    };

    auto invalid = profile;
    invalid.schemaVersion = 99;
    assert(!sensor::CalibrationProfileStore::save(path.string(), invalid, &error));
    assert(!error.empty());
    assert(!std::filesystem::exists(temporary));
    stillCommitted();

    const bool created = std::filesystem::create_directory(temporary);
    assert(created);
    auto replacement = profile;
    replacement.firmwareVersion = "1.2.2";
    assert(!sensor::CalibrationProfileStore::save(path.string(), replacement, &error));
    assert(!error.empty());
    assert(std::filesystem::is_directory(temporary));
    stillCommitted();
    assert(std::filesystem::remove(temporary));
    assert(sensor::CalibrationProfileStore::save(path.string(), replacement, &error));
    const auto recovered = sensor::CalibrationProfileStore::load(path.string(), profile.deviceId, &error);
    assert(recovered && recovered->firmwareVersion == replacement.firmwareVersion);
    assert(!std::filesystem::exists(temporary));
    std::cout << "Both rejected saves preserved the parsed committed profile; a subsequent save succeeded.\n";
}
