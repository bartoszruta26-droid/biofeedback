#include "sensor/CalibrationProfile.hpp"

#include <algorithm>
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <iostream>
#include <string>

#include <cstdlib>
#include <new>
#include <iostream>
#include <limits>

// This isolated test executable injects one failed ordinary allocation.
namespace { thread_local bool failNextAllocation = false; }
void* operator new(std::size_t size) {
    if (failNextAllocation) {
        failNextAllocation = false;
        throw std::bad_alloc();
    }
    if (void* p = std::malloc(size ? size : 1)) return p;
    throw std::bad_alloc();
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }

int main()
{
    // BF-036: the median accepts at most 1000 values, so bounded working
    // storage can avoid a heap allocation in its noexcept path.
    const std::vector<int32_t> boundedInput{10, 100, -20, 20};
    failNextAllocation = true;
    const auto medianWithoutHeap = sensor::CalibrationMath::medianRaw(boundedInput);
    const bool noHeapAllocation = failNextAllocation;
    failNextAllocation = false;
    if (!noHeapAllocation || !medianWithoutHeap || *medianWithoutHeap != 15.0 ||
        boundedInput != std::vector<int32_t>{10, 100, -20, 20}) {
        std::cerr << "BF-036: bounded median unexpectedly allocated or modified input\n";
        return 1;
    }
    std::vector<int32_t> boundary(1000, std::numeric_limits<int32_t>::min());
    for (std::size_t i = 500; i < boundary.size(); ++i)
        boundary[i] = std::numeric_limits<int32_t>::max();
    const auto boundaryMedian = sensor::CalibrationMath::medianRaw(boundary);
    if (!boundaryMedian || *boundaryMedian != -0.5) return 1;
    boundary.push_back(1);
    if (sensor::CalibrationMath::medianRaw(boundary)) return 1;

    // BF-RPI-C04: odd/even boundary counts and input-order invariance.
    const auto low = std::numeric_limits<int32_t>::min();
    const auto high = std::numeric_limits<int32_t>::max();
    for (const std::size_t count : {1u, 2u, 999u, 1000u}) {
        std::vector<int32_t> fixture(count, low);
        for (std::size_t i = (count + 1) / 2; i < count; ++i) fixture[i] = high;
        const double expected = count % 2 == 0 ? -0.5 : static_cast<double>(low);
        for (int order = 0; order < 2; ++order) {
            const auto before = fixture;
            const auto result = sensor::CalibrationMath::medianRaw(fixture);
            assert(result && *result == expected && fixture == before);
            std::reverse(fixture.begin(), fixture.end());
        }
    }
    assert(!sensor::CalibrationMath::medianRaw(std::vector<int32_t>(1001, 0)));

    const auto directory = std::filesystem::temp_directory_path() / "biofeedback-calibration-regression";
    std::filesystem::create_directories(directory);
    const auto path = (directory / "device-123.json").string();

    sensor::CalibrationProfile profile;
    profile.deviceId = "device-123";
    profile.firmwareVersion = "1.2.0";
    profile.zeroOffsetRaw = 100000.0;
    profile.scaleFactor = 9.81 / 23357.0;
    profile.referenceValue = 9.81;
    profile.referenceRaw = 123357;
    profile.sampleCount = 21;
    profile.createdAtUtc = "2026-11-07T00:00:00Z";

    std::string error;
    assert(profile.isValidFor("device-123"));
    // Finite inputs can still produce an infinite implied scale. In that
    // case an infinite tolerance must not make an invalid profile acceptable.
    auto overflowing = profile;
    overflowing.zeroOffsetRaw = 0.00000001;
    overflowing.referenceRaw = 0;
    overflowing.referenceValue = std::numeric_limits<double>::max();
    overflowing.scaleFactor = 1.0;
    assert(!sensor::CalibrationMath::scaleFromReference(
        overflowing.zeroOffsetRaw, overflowing.referenceRaw, overflowing.referenceValue));
    assert(!overflowing.isValidFor("device-123"));
    assert(!sensor::CalibrationProfileStore::save(path, overflowing, &error));
    assert(!error.empty());

    const auto oddMedian = sensor::CalibrationMath::medianRaw({10, 100, 20});
    const auto evenMedian = sensor::CalibrationMath::medianRaw({10, 20, 30, 40});
    assert(oddMedian && *oddMedian == 20.0);
    assert(evenMedian && *evenMedian == 25.0);
    assert(!sensor::CalibrationMath::medianRaw({}).has_value());
    const auto scale = sensor::CalibrationMath::scaleFromReference(100000.0, 123357, 9.81);
    assert(scale && *scale > 0.0);
    assert(!sensor::CalibrationMath::scaleFromReference(100.0, 100, 9.81).has_value());
    const auto converted = sensor::CalibrationMath::convertRaw(123357, 100000.0, *scale);
    assert(converted && std::abs(*converted - 9.81) < 1e-9);
    // A tensile load cell can produce decreasing ADC counts under load.
    // Signed scale preserves polarity and still yields positive reference force.
    const auto reverseScale = sensor::CalibrationMath::scaleFromReference(
        100000.0, 76542, 9.81);
    assert(reverseScale && *reverseScale < 0.0);
    const auto reverseConverted = sensor::CalibrationMath::convertRaw(
        76542, 100000.0, *reverseScale);
    assert(reverseConverted && std::abs(*reverseConverted - 9.81) < 1e-9);
    const auto reverseHalfLoad = sensor::CalibrationMath::convertRaw(
        88271, 100000.0, *reverseScale);
    const auto reverseZeroLoad = sensor::CalibrationMath::convertRaw(
        100000, 100000.0, *reverseScale);
    assert(reverseHalfLoad && std::abs(*reverseHalfLoad - 4.905) < 1e-9);
    assert(reverseZeroLoad && std::abs(*reverseZeroLoad) < 1e-12);

    // Tensile-positive presentation is controlled by raw_polarity, not by
    // the sign of a profile that may have been calibrated in compression.
    const auto tensileFromPositiveScale =
        sensor::CalibrationMath::convertRawWithPolarity(76542, 100000.0,
            std::abs(*reverseScale), -1);
    const auto tensileFromNegativeScale =
        sensor::CalibrationMath::convertRawWithPolarity(76542, 100000.0,
            *reverseScale, -1);
    const auto nativeDirection =
        sensor::CalibrationMath::convertRawWithPolarity(123357, 100000.0,
            *scale, 1);
    assert(tensileFromPositiveScale &&
           std::abs(*tensileFromPositiveScale - 9.81) < 1e-9);
    assert(tensileFromNegativeScale &&
           std::abs(*tensileFromNegativeScale - 9.81) < 1e-9);
    assert(nativeDirection && std::abs(*nativeDirection - 9.81) < 1e-9);
    assert(!sensor::CalibrationMath::convertRawWithPolarity(
        123357, 100000.0, *scale, 0).has_value());
    sensor::CalibrationProfile reverseProfile = profile;
    reverseProfile.referenceRaw = 76542;
    reverseProfile.scaleFactor = *reverseScale;
    assert(reverseProfile.isValidFor("device-123"));
    assert(!sensor::CalibrationMath::scaleFromReference(
        100000.0, 100000, 9.81).has_value());
    assert(!profile.isValidFor("different-device"));
    assert(sensor::CalibrationProfileStore::save(path, profile, &error));

    const auto loaded = sensor::CalibrationProfileStore::load(path, "device-123", &error);
    assert(loaded.has_value());
    assert(loaded->schemaVersion == sensor::CalibrationProfile::CurrentSchemaVersion);
    assert(loaded->deviceId == profile.deviceId);
    assert(loaded->unit == "g");
    assert(loaded->zeroOffsetRaw == profile.zeroOffsetRaw);
    assert(loaded->scaleFactor == profile.scaleFactor);

    profile.firmwareVersion = "1.2.1";
    assert(sensor::CalibrationProfileStore::save(path, profile, &error));
    const auto replaced = sensor::CalibrationProfileStore::load(path, "device-123", &error);
    assert(replaced && replaced->firmwareVersion == "1.2.1");

    assert(!sensor::CalibrationProfileStore::load(path, "different-device", &error).has_value());

    const auto snapshotBytes = [&] {
        std::ifstream input(path, std::ios::binary);
        assert(input.is_open());
        return std::string(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>());
    };
    const auto previousBytes = snapshotBytes();
    assert(!previousBytes.empty());
    profile.schemaVersion = 99;
    assert(!sensor::CalibrationProfileStore::save(path, profile, &error));
    assert(!error.empty());
    assert(snapshotBytes() == previousBytes);
    assert(!std::filesystem::exists(path + ".tmp"));
    const auto afterDecline = sensor::CalibrationProfileStore::load(path, "device-123", &error);
    assert(afterDecline && afterDecline->firmwareVersion == "1.2.1");

    std::filesystem::remove_all(directory);
    std::cout << "calibration_profile_regression: PASS\n";
    return 0;
}
