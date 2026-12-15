#include "training/RepetitionDetector.hpp"

#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <new>
#include <stdexcept>
#include <cmath>
#include <cstdint>
#include <vector>

using namespace biofeedback::training;

// Isolated executable: fail exactly the next ordinary allocation in this thread.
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

// Keep the test runnable on the pre-fix API.
template <typename Summary>
auto excludedCount(const Summary& summary, int)
    -> decltype(summary.excludedRepetitionCount) {
    return summary.excludedRepetitionCount;
}
template <typename Summary>
std::size_t excludedCount(const Summary&, long) {
    return std::numeric_limits<std::size_t>::max();
}

int main() {
    // BF-RPI-C10: exact synthetic time boundaries and one millisecond outside.
    for (std::uint32_t duration : {249u, 250u, 1000u, 1001u}) {
        RepetitionDetector boundary({50.0, 0.20, 0.10, 2.0, 250, 1000, 500});
        RepetitionRecord record;
        assert(!boundary.process(0, 0.0, true, record));
        assert(!boundary.process(100, 30.0, true, record));
        assert(boundary.isActive());
        for (std::uint32_t offset = 200; offset < duration; offset += 200)
            assert(!boundary.process(100 + offset, 30.0, true, record));
        const bool accepted = boundary.process(100 + duration, 0.0, true, record);
        assert(accepted == (duration >= 250 && duration <= 1000));
        assert(!boundary.isActive());
        if (accepted) assert(record.durationMs == duration);
        if (duration > 1000) {
            assert(!boundary.process(1200, 30.0, true, record) && !boundary.isActive());
            assert(!boundary.process(1300, 0.0, true, record) && !boundary.isActive());
            assert(!boundary.process(1400, 30.0, true, record) && boundary.isActive());
        }
    }
    for (std::uint32_t gap : {500u, 501u}) {
        RepetitionDetector boundary({50.0, 0.20, 0.10, 2.0, 250, 1000, 500});
        RepetitionRecord record;
        assert(!boundary.process(0, 0.0, true, record));
        assert(!boundary.process(100, 30.0, true, record));
        assert(!boundary.process(100 + gap, 30.0, true, record));
        assert(boundary.isActive() == (gap == 500));
        if (gap == 500) {
            assert(boundary.process(700, 0.0, true, record) && record.durationMs == 600);
        } else {
            assert(!boundary.process(700, 30.0, true, record) && !boundary.isActive());
            assert(!boundary.process(800, 0.0, true, record) && !boundary.isActive());
            assert(!boundary.process(900, 30.0, true, record) && boundary.isActive());
        }
    }

    RepetitionDetector detector({50.0, 0.20, 0.10, 2.0, 250, 30000, 500});
    RepetitionRecord rep;

    bool validationOk = true;
    const auto rejectsConfig = [](double minimum, double ratio) {
        RepDetectorConfig config;
        config.minimumActivationN = minimum;
        config.activationRatio = ratio;
        try { RepetitionDetector invalid(config); }
        catch (const std::invalid_argument&) { return true; }
        return false;
    };
    if (!rejectsConfig(0.0, 0.2) || !rejectsConfig(-1.0, 0.2) ||
        !rejectsConfig(std::numeric_limits<double>::quiet_NaN(), 0.2) ||
        !rejectsConfig(std::numeric_limits<double>::infinity(), 0.2) ||
        !rejectsConfig(2.0, 0.0) || !rejectsConfig(2.0, 1.1) ||
        !rejectsConfig(2.0, std::numeric_limits<double>::quiet_NaN()) ||
        !rejectsConfig(2.0, std::numeric_limits<double>::infinity())) {
        std::cerr << "BF-089: invalid activation configuration accepted\n";
        validationOk = false;
    }
    const RepetitionDetector validRatio({50.0, 1.0, 0.1, 2.0, 250, 30000, 500});
    if (validRatio.activationThresholdN() != 50.0) return 1;

    // BF-090: a reset/target change during sustained force must not
    // manufacture an activation edge. A fresh low sample must precede it.
    RepetitionDetector arming({50.0, 0.20, 0.10, 2.0, 250, 30000, 500});
    const auto requireNeutral = [&](std::uint32_t t) {
        if (arming.process(t, 30.0, true, rep) || arming.isActive() ||
            arming.process(t + 100, 25.0, true, rep) || arming.isActive() ||
            arming.process(t + 200, 0.0, true, rep) || arming.isActive() ||
            arming.process(t + 300, 30.0, true, rep) || !arming.isActive()) {
            std::cerr << "BF-090: detector armed without a new neutral baseline\n";
            return false;
        }
        return true;
    };
    if (!requireNeutral(100)) return 1;
    arming.reset();
    if (!requireNeutral(1000)) return 1;
    arming.setTargetForce(60.0);
    if (!requireNeutral(2000)) return 1;

    // A complete contraction: activation, peak, then release below hysteresis.
    assert(!detector.process(100, 0.0, true, rep));
    assert(!detector.process(200, 12.0, true, rep));
    assert(!detector.process(300, 30.0, true, rep));
    assert(!detector.process(400, 50.0, true, rep));
    assert(!detector.process(500, 42.0, true, rep));
    assert(detector.process(600, 4.0, true, rep));
    assert(rep.startTimestampMs == 200);
    assert(rep.endTimestampMs == 600);
    assert(rep.durationMs == 400);
    assert(rep.timeToPeakMs == 200);
    assert(std::abs(rep.peakForceN - 50.0) < 1e-9);
    assert(rep.meanForceN > 0.0);
    assert(rep.sampleCount == 5);
    assert(rep.samples.size() == rep.sampleCount);
    assert(rep.samples.front().timestampMs == rep.startTimestampMs);
    assert(rep.samples.back().timestampMs == rep.endTimestampMs);
    assert(!detector.isActive());

    // Simulate a process restart in the middle of a contraction.
    detector.reset();
    assert(!detector.process(1900, 0.0, true, rep));
    assert(!detector.process(2000, 15.0, true, rep));
    assert(!detector.process(2100, 28.0, true, rep));
    const auto snapshot = detector.snapshot();
    assert(snapshot.active && snapshot.samples.size() == 2);

    RepetitionDetector recovered({50.0, 0.20, 0.10, 2.0, 250, 30000, 500});
    assert(recovered.restore(snapshot));
    assert(recovered.isActive());
    assert(!recovered.process(2200, 45.0, true, rep));
    assert(recovered.process(2300, 4.0, true, rep));
    assert(rep.startTimestampMs == 2000);
    assert(rep.endTimestampMs == 2300);
    assert(rep.sampleCount == 4);
    assert(std::abs(rep.peakForceN - 45.0) < 1e-9);

    // BF-091/092/093: independently corrupt each derived checkpoint field.
    RepetitionDetector integrity({50.0, 0.20, 0.10, 2.0, 250, 30000, 500});
    if (!integrity.restore(snapshot)) return 1;
    auto wrongArea = snapshot;
    wrongArea.areaForceMs += 100.0;
    if (integrity.restore(wrongArea)) {
        std::cerr << "BF-091: inconsistent persisted integral accepted\n";
        validationOk = false;
    }
    auto wrongPeak = snapshot;
    wrongPeak.peakTimestampMs = wrongPeak.startTimestampMs;
    if (integrity.restore(wrongPeak)) {
        std::cerr << "BF-092: peak timestamp not tied to maximum sample\n";
        validationOk = false;
    }
    auto excessiveGap = snapshot;
    excessiveGap.lastTimestampMs = excessiveGap.startTimestampMs + 501;
    excessiveGap.peakTimestampMs = excessiveGap.lastTimestampMs;
    excessiveGap.samples.back().timestampMs = excessiveGap.lastTimestampMs;
    excessiveGap.areaForceMs = (excessiveGap.samples.front().forceN +
        excessiveGap.samples.back().forceN) * 0.5 * 501.0;
    if (integrity.restore(excessiveGap)) {
        std::cerr << "BF-093: excessive persisted sample gap accepted\n";
        validationOk = false;
    }
    if (!validationOk) return 1;
    const auto intact = integrity.snapshot();
    if (intact.areaForceMs != snapshot.areaForceMs ||
        intact.peakTimestampMs != snapshot.peakTimestampMs ||
        intact.lastTimestampMs != snapshot.lastTimestampMs) return 1;

    // A malformed checkpoint is rejected without modifying a separate
    // detector that was already restored from the valid snapshot.
    RepetitionDetector guarded({50.0, 0.20, 0.10, 2.0, 250, 30000, 500});
    assert(guarded.restore(snapshot));
    auto corrupt = snapshot;
    ++corrupt.sampleCount;
    assert(!guarded.restore(corrupt));
    auto unorderedSamples = snapshot;
    unorderedSamples.samples[1].timestampMs = unorderedSamples.samples[0].timestampMs;
    assert(!guarded.restore(unorderedSamples));
    assert(guarded.isActive());
    assert(guarded.process(2200, 45.0, true, rep) == false);
    assert(guarded.process(2300, 4.0, true, rep));
    assert(rep.startTimestampMs == 2000 && rep.endTimestampMs == 2300);
    assert(!guarded.isActive());
    assert(!guarded.process(2400, 0.0, true, rep));

    // A short spike is discarded, not counted as a repetition.
    detector.reset();
    assert(!detector.process(650, 0.0, true, rep));
    assert(!detector.process(700, 15.0, true, rep));
    assert(!detector.process(800, 0.0, true, rep));
    assert(!detector.isActive());

    // Invalid samples terminate an incomplete contraction; no fabricated rep.
    assert(!detector.process(900, 20.0, true, rep));
    assert(!detector.process(1000, 30.0, true, rep));
    assert(!detector.process(1010, 30.0, false, rep));
    assert(!detector.isActive());

    // A rejected sample inside the maximum gap still invalidates the contraction.
    RepetitionDetector shortGap;
    assert(!shortGap.process(0, 0.0, true, rep));
    assert(!shortGap.process(10, 30.0, true, rep));
    assert(shortGap.isActive());
    assert(!shortGap.process(20, 0.0, false, rep));
    assert(!shortGap.process(30, 30.0, true, rep));
    assert(!shortGap.isActive());
    assert(!shortGap.process(40, 0.0, true, rep));
    assert(!shortGap.process(50, 30.0, true, rep));
    assert(shortGap.isActive());

    // Missing sample intervals reset the active repetition.
    assert(!detector.process(1050, 0.0, true, rep));
    assert(!detector.process(1100, 20.0, true, rep));
    assert(!detector.process(1800, 25.0, true, rep));
    assert(!detector.isActive());

    // Device timestamp wrap is handled by unsigned elapsed-time arithmetic.
    detector.reset();
    assert(!detector.process(0xffffff80u, 0.0, true, rep));
    assert(!detector.process(0xfffffff0u, 15.0, true, rep));
    assert(!detector.process(0x00000090u, 25.0, true, rep));
    assert(detector.process(0x00000130u, 4.0, true, rep));
    assert(rep.durationMs == 320);

    // At 80 SPS, a complete short tubing repetition spans at least 10
    // acquired samples. Verify repeated contractions are segmented exactly once.
    RepetitionDetector fastDetector({50.0, 0.20, 0.10, 2.0, 120, 30000, 100});
    std::vector<RepetitionRecord> fastRepetitions;
    std::uint32_t fastTimestamp = 0;
    const double contraction[] = {0.0, 12.0, 20.0, 30.0, 40.0, 50.0,
                                  50.0, 40.0, 30.0, 20.0, 10.0, 4.0};
    for (int repetitionIndex = 0; repetitionIndex < 3; ++repetitionIndex) {
        for (double force : contraction) {
            if (fastDetector.process(fastTimestamp, force, true, rep))
                fastRepetitions.push_back(rep);
            fastTimestamp += 12; // 12.5 ms nominal period, integer device clock
        }
        // A confirmed low baseline rearms the detector between repetitions.
        assert(!fastDetector.process(fastTimestamp, 0.0, true, rep));
        fastTimestamp += 12;
    }
    assert(fastRepetitions.size() == 3);
    for (const auto& fastRep : fastRepetitions) {
        assert(fastRep.durationMs >= 120);
        assert(fastRep.peakForceN == 50.0);
    }
    assert(summarizeSeries(fastRepetitions, 50.0).repetitionCount == 3);

    std::vector<RepetitionRecord> series{
        {0, 400, 400, 200, 40.0, 20.0, 5, {}},
        {500, 900, 400, 180, 50.0, 22.0, 5, {}},
        {1000, 1400, 400, 220, 60.0, 24.0, 5, {}}
    };
    const auto summary = summarizeSeries(series, 50.0);
    assert(summary.repetitionCount == 3);
    assert(std::abs(summary.averagePeakForceN - 50.0) < 1e-9);
    assert(std::abs(summary.maximumPeakForceN - 60.0) < 1e-9);
    assert(std::abs(summary.averageDurationMs - 400.0) < 1e-9);
    assert(std::abs(summary.targetAchievementPercent - (200.0 / 3.0)) < 1e-9);
    assert(summary.peakForceCoefficientOfVariationPercent > 0.0);

    // BF-094: restoring a valid nonempty snapshot must not terminate the
    // process when allocating its sample buffer fails, nor change old state.
    RepetitionDetector allocationGuard({50.0, 0.20, 0.10, 2.0, 250, 30000, 500});
    const auto beforeAllocationFailure = allocationGuard.snapshot();
    failNextAllocation = true;
    const bool restoredWithoutMemory = allocationGuard.restore(snapshot);
    const bool allocationWasAttempted = !failNextAllocation;
    failNextAllocation = false;
    const auto afterAllocationFailure = allocationGuard.snapshot();
    if (!allocationWasAttempted || restoredWithoutMemory ||
        afterAllocationFailure.active != beforeAllocationFailure.active ||
        afterAllocationFailure.waitingForRelease != beforeAllocationFailure.waitingForRelease ||
        afterAllocationFailure.lastTimestampMs != beforeAllocationFailure.lastTimestampMs ||
        afterAllocationFailure.sampleCount != beforeAllocationFailure.sampleCount ||
        !afterAllocationFailure.samples.empty()) {
        std::cerr << "BF-094: allocation failure was not handled transactionally\n";
        return 1;
    }
    if (!allocationGuard.restore(snapshot) || !allocationGuard.isActive()) return 1;

    // BF-096: invalid metadata cannot contaminate the valid subset.
    // Summary-only historical records with no trace remain supported.
    const RepetitionRecord valid{0xfffffff0u, 84u, 100u, 50u, 40.0, 20.0, 5, {}};
    auto nanPeak = valid;
    nanPeak.peakForceN = std::numeric_limits<double>::quiet_NaN();
    auto invalidMean = valid;
    invalidMean.meanForceN = 41.0;
    auto wrongDuration = valid;
    wrongDuration.durationMs = 101;
    auto wrongPeakTime = valid;
    wrongPeakTime.timeToPeakMs = 101;
    auto noSamples = valid;
    noSamples.sampleCount = 0;
    auto inconsistentTrace = valid;
    inconsistentTrace.samples = {{valid.startTimestampMs, 20.0}, {84u, 0.0}};
    const auto mixed = summarizeSeries({valid, nanPeak, invalidMean, wrongDuration,
        wrongPeakTime, noSamples, inconsistentTrace}, 30.0);
    if (mixed.repetitionCount != 1 || excludedCount(mixed, 0) != 6 ||
        mixed.averagePeakForceN != 40.0 || mixed.maximumPeakForceN != 40.0 ||
        mixed.averageDurationMs != 100.0 || mixed.averageTimeToPeakMs != 50.0 ||
        mixed.targetAchievementPercent != 100.0 ||
        mixed.peakForceCoefficientOfVariationPercent != 0.0) {
        std::cerr << "BF-096: invalid records contaminated the series summary\n";
        return 1;
    }
    const auto allInvalid = summarizeSeries({nanPeak, wrongDuration}, 30.0);
    if (allInvalid.repetitionCount != 0 || excludedCount(allInvalid, 0) != 2 ||
        !std::isfinite(allInvalid.averagePeakForceN) ||
        allInvalid.targetAchievementPercent != 0.0) return 1;

    // Avoid overflow in means and variance even for representable extreme inputs.
    auto huge = valid;
    huge.peakForceN = std::numeric_limits<double>::max();
    huge.meanForceN = huge.peakForceN;
    const auto extreme = summarizeSeries({huge, huge, valid}, 30.0);
    if (extreme.repetitionCount != 3 || excludedCount(extreme, 0) != 0 ||
        !std::isfinite(extreme.averagePeakForceN) ||
        !std::isfinite(extreme.peakForceCoefficientOfVariationPercent)) {
        std::cerr << "BF-096: finite input overflowed aggregate statistics\n";
        return 1;
    }

    {
        RepetitionDetector detector;
        RepetitionRecord output;
        detector.process(0, 0, true, output);
        for (auto t : {1u, 2u}) {
            const auto before = detector.snapshot();
            failNextAllocation = true;
            try {
                detector.process(t, 20, true, output);
                // Vector growth policy may have left spare capacity.
                failNextAllocation = false;
                assert(t == 2 && detector.snapshot().sampleCount == 2);
                continue;
            } catch (const std::bad_alloc&) {}
            const auto after = detector.snapshot();
            assert(after.active == before.active && after.sampleCount == before.sampleCount);
            assert(after.lastTimestampMs == before.lastTimestampMs && after.areaForceMs == before.areaForceMs);
            assert(detector.restore(after));
            detector.process(t, 20, true, output);
        }
        detector.process(101, 20, true, output);
        assert(detector.process(121, 0, true, output));
        assert(output.samples.size() == 4 && detector.snapshot().samples.empty());
        assert(isValidRepetitionRecord(output));
    }
    {
        RepetitionDetector detector;
        RepetitionRecord output;
        auto stale = detector.snapshot();
        stale.lastTimestampMs = 7;
        assert(!detector.restore(stale));
        detector.process(0, 0, true, output);
        detector.process(1, 10, true, output);
        auto low = detector.snapshot();
        low.samples.front().forceN = low.previousForceN = low.peakForceN = 9;
        assert(!detector.restore(low));
        detector.process(2, 6, true, output);
        auto released = detector.snapshot();
        released.samples.back().forceN = released.previousForceN = 5;
        released.areaForceMs = 7.5;
        assert(!detector.restore(released));
        auto rounded = detector.snapshot();
        rounded.previousForceN += 1e-10;
        rounded.peakForceN -= 1e-10;
        assert(detector.restore(rounded));
        assert(detector.snapshot().previousForceN == 6 && detector.snapshot().peakForceN == 10);
    }
    {
        const auto limit = std::numeric_limits<std::uint32_t>::max();
        RepetitionDetector detector({50, .2, .1, 2, 1, limit, limit});
        RepetitionRecord output;
        detector.process(0, 0, true, output);
        detector.process(1, 20, true, output);
        detector.process(limit, 20, true, output);
        assert(!detector.process(2, 0, true, output));
        assert(detector.snapshot().waitingForRelease);
        detector.process(3, 0, true, output);
        for (unsigned i = 4; i < 100004; ++i) detector.process(i, 20, true, output);
        assert(detector.restore(detector.snapshot()));
        assert(!detector.process(100004, 0, true, output));
        assert(detector.snapshot().waitingForRelease);
    }
    {
        RepetitionDetector detector;
        RepetitionRecord output;
        const double high = std::numeric_limits<double>::max();
        detector.process(0, 0, true, output);
        detector.process(1, high, true, output);
        detector.process(2, high, true, output);
        assert(detector.snapshot().areaForceMs == high);
        assert(detector.restore(detector.snapshot()));
        detector.process(3, high, true, output);
        assert(detector.snapshot().waitingForRelease && !detector.isActive());
    }
    {
        using Error = RepetitionRecordError;
        assert(validateRepetitionRecord(valid) == Error::None);
        assert(validateRepetitionRecord(nanPeak) == Error::InvalidForce);
        assert(validateRepetitionRecord(wrongDuration) == Error::InvalidDuration);
        assert(validateRepetitionRecord(wrongPeakTime) == Error::InvalidPeakTime);
        assert(validateRepetitionRecord(inconsistentTrace) == Error::InvalidCount);

        // Wrap at 2^32. Two intervals of 10 and 90 ms with means 15 and 10 N.
        const RepetitionRecord trace{0xfffffff0u, 84, 100, 10, 20, 10.5, 3,
            {{0xfffffff0u, 10}, {0xfffffffau, 20}, {84, 0}}};
        assert(validateRepetitionRecord(trace) == Error::None);
        auto bad = trace;
        bad.samples.front().timestampMs++;
        assert(validateRepetitionRecord(bad) == Error::TraceBoundary);
        bad = trace;
        bad.samples[1].forceN = -1;
        assert(validateRepetitionRecord(bad) == Error::TraceForce);
        bad = trace;
        bad.samples[1].timestampMs = trace.startTimestampMs;
        assert(validateRepetitionRecord(bad) == Error::TraceOrder);
        bad = trace;
        bad.timeToPeakMs++;
        assert(validateRepetitionRecord(bad) == Error::PeakMismatch);
        bad = trace;
        bad.meanForceN += 1e-10;
        assert(isValidRepetitionRecord(bad));
        bad.meanForceN = 10;
        assert(validateRepetitionRecord(bad) == Error::MeanMismatch);
        const auto subset = summarizeSeries({trace, bad, valid}, 30);
        assert(subset.repetitionCount == 2 && subset.excludedRepetitionCount == 1);
        assert(subset.targetAchievementPercent == 50 && subset.averagePeakForceN == 30);

        const double high = std::numeric_limits<double>::max();
        RepetitionRecord flat{0, 100, 100, 0, high, high, 3, {{0, high}, {1, high}, {100, high}}};
        assert(isValidRepetitionRecord(flat));
        const auto span = std::numeric_limits<std::uint32_t>::max();
        const RepetitionRecord pulse{0, span, span, 0, 2.0 * span, 1, 3,
            {{0, 2.0 * span}, {1, 0}, {span, 0}}};
        assert(isValidRepetitionRecord(pulse));
        flat.timeToPeakMs = 1;
        assert(validateRepetitionRecord(flat) == Error::PeakMismatch);
    }
    {
        SeriesAccumulator running(40);
        assert(running.hasTarget() && !running.summary().repetitionCount);
        assert(running.add(nanPeak) == RepetitionRecordError::InvalidForce);
        assert(running.summary().excludedRepetitionCount == 1 && running.totalDurationMs() == 0);
        auto zero = valid;
        zero.peakForceN = zero.meanForceN = 0;
        zero.endTimestampMs += 200;
        zero.durationMs += 200;
        running.add(zero);
        assert(running.summary().peakForceCoefficientOfVariationPercent == 0);
        running.add(valid);
        const auto first = running.summary();
        assert(first.averagePeakForceN == 20 && first.peakForceCoefficientOfVariationPercent == 100);
        assert(running.totalDurationMs() == 400 && running.durationWeightedMeanForceN() == 5);
        assert(running.targetHits() == 1 && first.targetAchievementPercent == 50);
        auto high = valid;
        high.peakForceN = 80;
        running.add(high);
        assert(first.repetitionCount == 2 && running.summary().repetitionCount == 3);
        assert(std::abs(running.summary().peakForceCoefficientOfVariationPercent -
                        std::sqrt(2.0 / 3.0) * 100) < 1e-10);
        const auto reversed = summarizeSeries({high, valid, zero}, 40);
        assert(std::abs(reversed.averagePeakForceN - running.summary().averagePeakForceN) < 1e-10);
        assert(std::abs(reversed.peakForceCoefficientOfVariationPercent -
                        running.summary().peakForceCoefficientOfVariationPercent) < 1e-10);
        running.reset();
        assert(running.hasTarget() && !running.targetHits() && !running.totalDurationMs());
        assert(!running.summary().excludedRepetitionCount && !running.summary().repetitionCount);
        SeriesAccumulator noTarget(nanPeak.peakForceN);
        noTarget.add(huge);
        noTarget.add(huge);
        assert(!noTarget.hasTarget() && !noTarget.targetHits());
        assert(noTarget.durationWeightedMeanForceN() == huge.meanForceN);
    }
    return 0;
}
