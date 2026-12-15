#include "training/RepetitionDetector.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <new>
#include <stdexcept>
#include <utility>

namespace biofeedback::training {

namespace {
constexpr std::size_t maxSamples = 100000;

double intervalArea(double a, double b, std::uint32_t delta) noexcept {
    // Halve before adding when the sum would exceed double's range.
    const double mean = a > std::numeric_limits<double>::max() - b
        ? a * 0.5 + b * 0.5 : (a + b) * 0.5;
    return mean * delta;
}
}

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
    // Commit scalar state only after the potentially throwing append.
    m_samples.push_back({timestampMs, forceN});
    m_active = true;
    m_startTimestampMs = timestampMs;
    m_lastTimestampMs = timestampMs;
    m_peakTimestampMs = timestampMs;
    m_peakForceN = forceN;
    m_areaForceMs = 0.0;
    m_previousForceN = forceN;
    m_sampleCount = 1;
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

    // Account for a device wrap without allowing total elapsed time to wrap.
    const auto durationMs = static_cast<std::uint64_t>(m_lastTimestampMs - m_startTimestampMs)
                          + deltaMs;
    if (durationMs > m_config.maximumDurationMs || m_samples.size() >= maxSamples) {
        reset();
        m_waitingForRelease = true;
        return false;
    }

    const double area = m_areaForceMs + intervalArea(m_previousForceN, forceN, deltaMs);
    if (!std::isfinite(area)) {
        reset();
        return false;
    }
    m_samples.push_back({timestampMs, forceN});
    m_areaForceMs = area;
    m_lastTimestampMs = timestampMs;
    m_previousForceN = forceN;
    ++m_sampleCount;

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
    completed.durationMs = static_cast<std::uint32_t>(durationMs);
    completed.timeToPeakMs = m_peakTimestampMs - m_startTimestampMs;
    completed.peakForceN = m_peakForceN;
    completed.meanForceN = m_areaForceMs / static_cast<double>(durationMs);
    completed.sampleCount = m_sampleCount;
    completed.samples = std::move(m_samples);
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
        value.samples.size() > maxSamples ||
        !std::isfinite(value.peakForceN) || value.peakForceN < 0.0 ||
        !std::isfinite(value.areaForceMs) || value.areaForceMs < 0.0 ||
        !std::isfinite(value.previousForceN) || value.previousForceN < 0.0 ||
        value.sampleCount != value.samples.size() ||
        (!value.active && (!value.samples.empty() || value.startTimestampMs != 0 ||
            value.lastTimestampMs != 0 || value.peakTimestampMs != 0 ||
            value.peakForceN != 0 || value.previousForceN != 0 || value.areaForceMs != 0)) ||
        (value.active && (value.sampleCount == 0 ||
            value.samples.front().forceN < activationThresholdN() ||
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
        if (!std::isfinite(sample.forceN) || sample.forceN <= releaseThresholdN()) return false;
        const std::uint32_t offset = sample.timestampMs - value.startTimestampMs;
        if (offset > value.lastTimestampMs - value.startTimestampMs ||
            (index > 0 && offset <= previousOffset)) return false;
        if (index > 0) {
            const auto delta = offset - previousOffset;
            if (delta > m_config.maximumSampleGapMs) return false;
            recomputedArea += intervalArea(value.samples[index - 1].forceN, sample.forceN, delta);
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
    m_peakForceN = maximumSampleForce;
    m_areaForceMs = recomputedArea;
    m_previousForceN = value.active ? stagedSamples.back().forceN : 0.0;
    m_sampleCount = value.sampleCount;
    m_samples.swap(stagedSamples);
    return true;
}

RepetitionRecordError validateRepetitionRecord(const RepetitionRecord& rep) noexcept {
    using Error = RepetitionRecordError;
    if (!std::isfinite(rep.peakForceN) || !std::isfinite(rep.meanForceN) ||
        rep.peakForceN < 0.0 || rep.meanForceN < 0.0 ||
        rep.meanForceN - rep.peakForceN > 1e-9 * std::max(1.0, rep.peakForceN))
        return Error::InvalidForce;
    if (!rep.durationMs || rep.durationMs != rep.endTimestampMs - rep.startTimestampMs)
        return Error::InvalidDuration;
    if (rep.timeToPeakMs > rep.durationMs) return Error::InvalidPeakTime;
    if (rep.sampleCount < 2) return Error::InvalidCount;

    // Legacy persisted summaries can omit the raw trace. Do not invent it.
    if (rep.samples.empty()) return Error::None;
    if (rep.samples.size() != rep.sampleCount) return Error::InvalidCount;
    if (rep.samples.front().timestampMs != rep.startTimestampMs ||
        rep.samples.back().timestampMs != rep.endTimestampMs)
        return Error::TraceBoundary;

    std::uint32_t previousOffset = 0, peakOffset = 0;
    double peak = 0.0, mean = 0.0;
    for (std::size_t index = 0; index < rep.samples.size(); ++index) {
        const auto& sample = rep.samples[index];
        const std::uint32_t offset = sample.timestampMs - rep.startTimestampMs;
        if (!std::isfinite(sample.forceN) || sample.forceN < 0.0)
            return Error::TraceForce;
        if (offset > rep.durationMs || (index != 0 && offset <= previousOffset))
            return Error::TraceOrder;
        if (index != 0) {
            // Online trapezoidal mean avoids forming force * duration, which
            // may overflow even when the final mean is representable.
            const double midpoint = intervalArea(rep.samples[index - 1].forceN, sample.forceN, 1);
            // Start from the larger time share to avoid cancellation when
            // a single long interval dominates a short, high-force prefix.
            const auto delta = offset - previousOffset;
            if (delta <= previousOffset)
                mean += (midpoint - mean) * (static_cast<double>(delta) / offset);
            else
                mean = midpoint + (mean - midpoint) * (static_cast<double>(previousOffset) / offset);
        }
        previousOffset = offset;
        if (index == 0 || sample.forceN > peak) {
            peak = sample.forceN;
            peakOffset = offset;
        }
    }
    if (std::abs(peak - rep.peakForceN) > 1e-9 * std::max(1.0, peak) ||
        peakOffset != rep.timeToPeakMs)
        return Error::PeakMismatch;
    if (!std::isfinite(mean) || std::abs(mean - rep.meanForceN) > 1e-9 * std::max(1.0, mean))
        return Error::MeanMismatch;
    return Error::None;
}

bool isValidRepetitionRecord(const RepetitionRecord& rep) noexcept {
    return validateRepetitionRecord(rep) == RepetitionRecordError::None;
}

SeriesAccumulator::SeriesAccumulator(double targetForceN) noexcept
    : target_(std::isfinite(targetForceN) && targetForceN > 0.0 ? targetForceN : 0.0) {}

RepetitionRecordError SeriesAccumulator::add(const RepetitionRecord& rep) noexcept {
    const auto error = validateRepetitionRecord(rep);
    if (error != RepetitionRecordError::None) {
        ++excluded_;
        return error;
    }
    const double nextDuration = duration_ + rep.durationMs;
    if (duration_ < rep.durationMs)
        weightedForce_ = rep.meanForceN + (weightedForce_ - rep.meanForceN) * (duration_ / nextDuration);
    else
        weightedForce_ += (rep.meanForceN - weightedForce_) * (rep.durationMs / nextDuration);
    duration_ = nextDuration;
    peakTimeSum_ += rep.timeToPeakMs;
    if (hasTarget() && rep.peakForceN >= target_) ++hits_;

    // Keep Welford moments in units of the largest peak seen so far.
    // A scale change affects the first and second moments differently.
    if (rep.peakForceN > maximum_) {
        const double ratio = maximum_ / rep.peakForceN;
        mean_ *= ratio;
        m2_ *= ratio * ratio;
        maximum_ = rep.peakForceN;
    }
    const double scaled = maximum_ > 0.0 ? rep.peakForceN / maximum_ : 0.0;
    const double delta = scaled - mean_;
    mean_ += delta / static_cast<double>(++count_);
    m2_ += delta * (scaled - mean_);
    return RepetitionRecordError::None;
}

SeriesSummary SeriesAccumulator::summary() const noexcept {
    SeriesSummary result;
    result.excludedRepetitionCount = excluded_;
    result.repetitionCount = count_;
    if (!count_) return result;
    const double count = static_cast<double>(count_);
    result.maximumPeakForceN = maximum_;
    result.averageDurationMs = duration_ / count;
    result.averageTimeToPeakMs = peakTimeSum_ / count;
    result.averagePeakForceN = maximum_ * std::clamp(mean_, 0.0, 1.0);
    if (mean_ > 0.0)
        result.peakForceCoefficientOfVariationPercent =
            std::sqrt(std::max(0.0, m2_ / count)) / mean_ * 100.0;
    result.targetAchievementPercent = static_cast<double>(hits_) / count * 100.0;
    return result;
}

SeriesSummary summarizeSeries(const std::vector<RepetitionRecord>& repetitions,
                              double targetForceN) noexcept {
    SeriesAccumulator accumulator(targetForceN);
    for (const auto& rep : repetitions) accumulator.add(rep);
    return accumulator.summary();
}

} // namespace biofeedback::training
