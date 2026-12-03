#include "training/RepetitionDetector.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <new>
#include <stdexcept>

namespace biofeedback::training {

RepetitionDetector::RepetitionDetector(RepDetectorConfig config)
    : m_config(config) {
    if (!std::isfinite(m_config.targetForceN) || m_config.targetForceN < 0.0)
        m_config.targetForceN = 0.0;
    if (!std::isfinite(m_config.minimumActivationN) || m_config.minimumActivationN <= 0.0 ||
        !std::isfinite(m_config.activationRatio) || m_config.activationRatio <= 0.0 ||
        m_config.activationRatio > 1.0)
        throw std::invalid_argument("Invalid repetition detector activation configuration");
    if (!std::isfinite(m_config.releaseRatio) || m_config.releaseRatio < 0.0 ||
        m_config.releaseRatio >= m_config.activationRatio)
        m_config.releaseRatio = m_config.activationRatio * 0.5;
    if (m_config.minimumDurationMs == 0) m_config.minimumDurationMs = 1;
    if (m_config.maximumDurationMs < m_config.minimumDurationMs)
        m_config.maximumDurationMs = m_config.minimumDurationMs;
    if (m_config.maximumSampleGapMs == 0) m_config.maximumSampleGapMs = 500;
}

void RepetitionDetector::setTargetForce(double targetForceN) {
    m_config.targetForceN = std::isfinite(targetForceN) && targetForceN > 0.0
        ? targetForceN : 0.0;
    reset();
}

double RepetitionDetector::activationThresholdN() const noexcept {
    return std::max(m_config.minimumActivationN,
                    m_config.targetForceN * m_config.activationRatio);
}

double RepetitionDetector::releaseThresholdN() const noexcept {
    return std::max(0.0, activationThresholdN() *
                         (m_config.releaseRatio / m_config.activationRatio));
}

void RepetitionDetector::reset() noexcept {
    m_active = false;
    m_waitingForRelease = true;
    m_startTimestampMs = 0;
    m_lastTimestampMs = 0;
    m_peakTimestampMs = 0;
    m_peakForceN = 0.0;
    m_areaForceMs = 0.0;
    m_previousForceN = 0.0;
    m_sampleCount = 0;
    m_samples.clear();
}

void RepetitionDetector::begin(std::uint32_t timestampMs, double forceN) {
    m_active = true;
    m_startTimestampMs = timestampMs;
    m_lastTimestampMs = timestampMs;
    m_peakTimestampMs = timestampMs;
    m_peakForceN = forceN;
    m_areaForceMs = 0.0;
    m_previousForceN = forceN;
    m_sampleCount = 1;
    m_samples.clear();
    m_samples.push_back({timestampMs, forceN});
}

bool RepetitionDetector::process(std::uint32_t timestampMs, double forceN, bool valid,
                                 RepetitionRecord& completed) {
    if (!valid || !std::isfinite(forceN) || forceN < 0.0) {
        reset();
        m_waitingForRelease = true;
        return false;
    }

    if (!m_active) {
        // After a data gap or invalid sample, require a confirmed baseline
        // before re-arming. Otherwise a sustained contraction could be
        // counted again from its middle as a new, truncated repetition.
        if (m_waitingForRelease) {
            if (forceN <= releaseThresholdN()) m_waitingForRelease = false;
            return false;
        }
        if (forceN >= activationThresholdN()) begin(timestampMs, forceN);
        return false;
    }

    // Unsigned subtraction deliberately handles the 32-bit device clock wrap.
    const std::uint32_t deltaMs = timestampMs - m_lastTimestampMs;
    if (deltaMs == 0 || deltaMs > m_config.maximumSampleGapMs) {
        // A missing/duplicated interval makes the contraction boundary unknown.
        // Discard the partial repetition and wait for a fresh low-to-high edge.
        reset();
        m_waitingForRelease = true;
        return false;
    }

    const std::uint32_t durationMs = timestampMs - m_startTimestampMs;
    if (durationMs > m_config.maximumDurationMs) {
        reset();
        m_waitingForRelease = true;
        return false;
    }

    m_areaForceMs += (m_previousForceN + forceN) * 0.5 * deltaMs;
    m_lastTimestampMs = timestampMs;
    m_previousForceN = forceN;
    ++m_sampleCount;
    m_samples.push_back({timestampMs, forceN});

    if (forceN > m_peakForceN) {
        m_peakForceN = forceN;
        m_peakTimestampMs = timestampMs;
    }

    if (forceN > releaseThresholdN()) return false;

    if (durationMs < m_config.minimumDurationMs) {
        reset();
        m_waitingForRelease = false; // current valid release sample is the baseline
        return false;
    }

    completed.startTimestampMs = m_startTimestampMs;
    completed.endTimestampMs = timestampMs;
    completed.durationMs = durationMs;
    completed.timeToPeakMs = m_peakTimestampMs - m_startTimestampMs;
    completed.peakForceN = m_peakForceN;
    completed.meanForceN = m_areaForceMs / static_cast<double>(durationMs);
    completed.sampleCount = m_sampleCount;
    completed.samples = m_samples;
    reset();
    m_waitingForRelease = false; // completed contraction ended at a valid release
    return true;
}


RepetitionDetectorSnapshot RepetitionDetector::snapshot() const {
    RepetitionDetectorSnapshot result;
    result.active = m_active;
    result.waitingForRelease = m_waitingForRelease;
    result.startTimestampMs = m_startTimestampMs;
    result.lastTimestampMs = m_lastTimestampMs;
    result.peakTimestampMs = m_peakTimestampMs;
    result.peakForceN = m_peakForceN;
    result.areaForceMs = m_areaForceMs;
    result.previousForceN = m_previousForceN;
    result.sampleCount = m_sampleCount;
    result.samples = m_samples;
    return result;
}

bool RepetitionDetector::restore(const RepetitionDetectorSnapshot& value) noexcept {
    if (value.version != 1 || (value.active && value.waitingForRelease) ||
        value.samples.size() > 100000 ||
        !std::isfinite(value.peakForceN) || value.peakForceN < 0.0 ||
        !std::isfinite(value.areaForceMs) || value.areaForceMs < 0.0 ||
        !std::isfinite(value.previousForceN) || value.previousForceN < 0.0 ||
        value.sampleCount != value.samples.size() ||
        (!value.active && !value.samples.empty()) ||
        (value.active && (value.sampleCount == 0 ||
            value.lastTimestampMs - value.startTimestampMs > m_config.maximumDurationMs ||
            value.peakTimestampMs - value.startTimestampMs >
                value.lastTimestampMs - value.startTimestampMs ||
            value.samples.front().timestampMs != value.startTimestampMs ||
            value.samples.back().timestampMs != value.lastTimestampMs))) {
        return false;
    }
    std::uint32_t previousOffset = 0;
    double maximumSampleForce = 0.0;
    std::uint32_t maximumSampleTimestamp = value.startTimestampMs;
    double recomputedArea = 0.0;
    for (std::size_t index = 0; index < value.samples.size(); ++index) {
        const auto& sample = value.samples[index];
        if (!std::isfinite(sample.forceN) || sample.forceN < 0.0) return false;
        const std::uint32_t offset = sample.timestampMs - value.startTimestampMs;
        if (offset > value.lastTimestampMs - value.startTimestampMs ||
            (index > 0 && offset <= previousOffset)) return false;
        if (index > 0) {
            const auto delta = offset - previousOffset;
            if (delta > m_config.maximumSampleGapMs) return false;
            recomputedArea += (value.samples[index - 1].forceN + sample.forceN) * 0.5 * delta;
            if (!std::isfinite(recomputedArea)) return false;
        }
        previousOffset = offset;
        // Match begin()/process(): ties retain the first maximum.
        if (index == 0 || sample.forceN > maximumSampleForce) {
            maximumSampleForce = sample.forceN;
            maximumSampleTimestamp = sample.timestampMs;
        }
    }
    if (value.active &&
        (std::abs(maximumSampleForce - value.peakForceN) > 1e-9 ||
         std::abs(value.samples.back().forceN - value.previousForceN) > 1e-9 ||
         value.peakTimestampMs != maximumSampleTimestamp ||
         std::abs(recomputedArea - value.areaForceMs) >
             1e-9 * std::max(1.0, recomputedArea)))
        return false;
    // Allocate before touching any existing state. The public restore contract
    // remains noexcept and a failed copy must leave the detector unchanged.
    std::vector<ForceSample> stagedSamples;
    try {
        stagedSamples = value.samples;
    } catch (const std::bad_alloc&) {
        return false;
    }
    m_active = value.active;
    m_waitingForRelease = value.waitingForRelease;
    m_startTimestampMs = value.startTimestampMs;
    m_lastTimestampMs = value.lastTimestampMs;
    m_peakTimestampMs = value.peakTimestampMs;
    m_peakForceN = value.peakForceN;
    m_areaForceMs = recomputedArea;
    m_previousForceN = value.previousForceN;
    m_sampleCount = value.sampleCount;
    m_samples.swap(stagedSamples);
    return true;
}

SeriesSummary summarizeSeries(const std::vector<RepetitionRecord>& repetitions,
                              double targetForceN) noexcept {
    SeriesSummary result;
    result.repetitionCount = repetitions.size();
    if (repetitions.empty()) return result;

    double sumPeak = 0.0;
    double sumDuration = 0.0;
    double sumTimeToPeak = 0.0;
    double sumSquaredDeviation = 0.0;
    std::size_t targetHits = 0;

    for (const auto& rep : repetitions) {
        sumPeak += rep.peakForceN;
        sumDuration += rep.durationMs;
        sumTimeToPeak += rep.timeToPeakMs;
        result.maximumPeakForceN = std::max(result.maximumPeakForceN, rep.peakForceN);
        if (targetForceN > 0.0 && rep.peakForceN >= targetForceN) ++targetHits;
    }

    const double count = static_cast<double>(repetitions.size());
    result.averagePeakForceN = sumPeak / count;
    result.averageDurationMs = sumDuration / count;
    result.averageTimeToPeakMs = sumTimeToPeak / count;

    for (const auto& rep : repetitions) {
        const double difference = rep.peakForceN - result.averagePeakForceN;
        sumSquaredDeviation += difference * difference;
    }
    const double standardDeviation = std::sqrt(sumSquaredDeviation / count);
    if (result.averagePeakForceN > std::numeric_limits<double>::epsilon()) {
        result.peakForceCoefficientOfVariationPercent =
            standardDeviation / result.averagePeakForceN * 100.0;
    }
    result.targetAchievementPercent = targetForceN > 0.0
        ? static_cast<double>(targetHits) / count * 100.0 : 0.0;
    return result;
}

} // namespace biofeedback::training
