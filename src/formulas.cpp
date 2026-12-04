#include "formulas.hpp"
#include <cmath>
#include <algorithm>
#include <numeric>
#include <stdexcept>
#include <limits>

// ============================================================================
// BiomechanicalParams - Implementacja
// ============================================================================

BiomechanicalParams::BiomechanicalParams() {
    reset();
}

void BiomechanicalParams::reset() {
    availability.fill(ParameterAvailability::InsufficientData);
    // Kategoria 1: Parametry Siłowe
    F_peak = 0.0; F_mean = 0.0; F_min = 0.0; F_range = 0.0;
    F_set_mean = 0.0; F_set_peak = 0.0; W_total = 0.0; W_rep_avg = 0.0;
    I_impulse = 0.0; I_set_avg = 0.0;
    
    // Kategoria 2: Parametry Czasowe
    T_rep = 0.0; T_conc = 0.0; T_ecc = 0.0; R_CE = 0.0;
    T_rest_rep = 0.0; T_set = 0.0; T_rest_set = 0.0; T_rep_avg = 0.0;
    v_avg = 0.0; f_rep = 0.0;
    
    // Kategoria 3: Parametry Mocy i Energii
    P_peak = 0.0; P_rep_avg = 0.0; P_set_avg = 0.0; E_total = 0.0;
    P_norm = 0.0; RFD = 0.0; RFD_set_avg = 0.0; RFD_max = 0.0;
    E_elastic = 0.0; eta = 0.0;
    
    // Kategoria 4: Parametry Zmienności
    sigma_F = 0.0; CV_F = 0.0; FI_set = 0.0; FI_inter = 0.0;
    MCI = 0.0; PSI = 0.0; Var_T = 0.0; SI = 0.0; H_entropy = 0.0; BPR = 0.0;
    
    // Kategoria 5: Parametry Postępu
    F_grand_mean = 0.0; I_total = 0.0; V_training = 0.0; INT = 0.0;
    D_training = 0.0; SEI = 0.0; FMC = 0.0; ISI = 0.0;
    TUT_avg = 0.0; TUT_total = 0.0;
    
    // Kategoria 6: Parametry Zaawansowane (51-60)
    MQS = 0.0; NML = 0.0; PSE = 0.0;
    TRI = 0.0; IRI = 0.0; TAI = 0.0; MEI = 0.0;
    LBI = 0.0; FRI = 0.0; CTS = 0.0;
    
    // Kategoria 7: Parametry Dodatkowe (61-65)
    FG = 0.0; ESI = 0.0; BRC = 0.0; CEI = 0.0; LPT = 0.0;
}

const char* BiomechanicalParams::parameterUnit(std::size_t index) noexcept
{
    static constexpr const char* units[ParameterCount] = {
        "N", "N", "N", "N", "N", "N", "J", "J", "N·s", "N·s", "s", "s", "s", "—", "s", "s", "s", "s", "m/s", "Hz", "W", "W", "W", "J", "W/kg", "N/s", "N/s", "N/s", "J", "%", "N", "%", "%", "%", "—", "—", "s²", "N/s²", "bit", "—", "N", "N·s", "N²", "%", "powt./s", "m/s", "%", "%", "s", "s", "—", "N²", "—", "—", "1/s", "—", "m/(N·s)", "—", "%", "—", "—", "N/s", "—", "—", "%"
    };
    return index < ParameterCount ? units[index] : "";
}

bool BiomechanicalParams::isElasticModelDerived(std::size_t index) noexcept {
    switch (index) {
        case 6: case 7: case 18: case 20: case 21: case 22: case 23:
        case 24: case 28: case 45: case 55: case 56: case 57:
            return true;
        default: return false;
    }
}

const char* BiomechanicalParams::parameterDefinition(std::size_t index) noexcept {
    switch (index) {
        case 1: return "Średnia ważona czasem dla poprawnych sąsiednich próbek; przy braku odcinka średnia próbek.";
        case 4: return "Średnia arytmetyczna średnich poszczególnych powtórzeń.";
        case 40: return "Średnia średnich serii ważona liczbą powtórzeń, a nie czasem trwania.";
        case 52: return "Ocena stabilności postawy wymaga dodatkowego czujnika; przebieg siły nie jest pomiarem postawy.";
        case 54: return "Niewalidowany klinicznie wskaźnik heurystyczny siły i czasu; nie jest prawdopodobieństwem urazu.";
        default: return "";
    }
}

std::array<double, BiomechanicalParams::ParameterCount> BiomechanicalParams::values() const noexcept
{
    return {F_peak, F_mean, F_min, F_range, F_set_mean, F_set_peak, W_total, W_rep_avg, I_impulse, I_set_avg, T_rep, T_conc, T_ecc, R_CE, T_rest_rep, T_set, T_rest_set, T_rep_avg, v_avg, f_rep, P_peak, P_rep_avg, P_set_avg, E_total, P_norm, RFD, RFD_set_avg, RFD_max, E_elastic, eta, sigma_F, CV_F, FI_set, FI_inter, MCI, PSI, Var_T, SI, H_entropy, BPR, F_grand_mean, I_total, V_training, INT, D_training, SEI, FMC, ISI, TUT_avg, TUT_total, MQS, NML, PSE, TRI, IRI, TAI, MEI, LBI, FRI, CTS, FG, ESI, BRC, CEI, LPT};
}

void BiomechanicalParams::assignValues(
    const std::array<double, BiomechanicalParams::ParameterCount>& v) noexcept
{
    F_peak = v[0];
    F_mean = v[1];
    F_min = v[2];
    F_range = v[3];
    F_set_mean = v[4];
    F_set_peak = v[5];
    W_total = v[6];
    W_rep_avg = v[7];
    I_impulse = v[8];
    I_set_avg = v[9];
    T_rep = v[10];
    T_conc = v[11];
    T_ecc = v[12];
    R_CE = v[13];
    T_rest_rep = v[14];
    T_set = v[15];
    T_rest_set = v[16];
    T_rep_avg = v[17];
    v_avg = v[18];
    f_rep = v[19];
    P_peak = v[20];
    P_rep_avg = v[21];
    P_set_avg = v[22];
    E_total = v[23];
    P_norm = v[24];
    RFD = v[25];
    RFD_set_avg = v[26];
    RFD_max = v[27];
    E_elastic = v[28];
    eta = v[29];
    sigma_F = v[30];
    CV_F = v[31];
    FI_set = v[32];
    FI_inter = v[33];
    MCI = v[34];
    PSI = v[35];
    Var_T = v[36];
    SI = v[37];
    H_entropy = v[38];
    BPR = v[39];
    F_grand_mean = v[40];
    I_total = v[41];
    V_training = v[42];
    INT = v[43];
    D_training = v[44];
    SEI = v[45];
    FMC = v[46];
    ISI = v[47];
    TUT_avg = v[48];
    TUT_total = v[49];
    MQS = v[50];
    NML = v[51];
    PSE = v[52];
    TRI = v[53];
    IRI = v[54];
    TAI = v[55];
    MEI = v[56];
    LBI = v[57];
    FRI = v[58];
    CTS = v[59];
    FG = v[60];
    ESI = v[61];
    BRC = v[62];
    CEI = v[63];
    LPT = v[64];
}

const char* BiomechanicalParams::parameterName(std::size_t index) noexcept
{
    static constexpr const char* names[ParameterCount] = {
        "F_peak", "F_mean", "F_min", "F_range", "F_set_mean", "F_set_peak", "W_total", "W_rep_avg", "I_impulse", "I_set_avg", "T_rep", "T_conc", "T_ecc", "R_CE", "T_rest_rep", "T_set", "T_rest_set", "T_rep_avg", "v_avg", "f_rep", "P_peak", "P_rep_avg", "P_set_avg", "E_total", "P_norm", "RFD", "RFD_set_avg", "RFD_max", "E_elastic", "eta", "sigma_F", "CV_F", "FI_set", "FI_inter", "MCI", "PSI", "Var_T", "SI", "H_entropy", "BPR", "F_grand_mean", "I_total", "V_training", "INT", "D_training", "SEI", "FMC", "ISI", "TUT_avg", "TUT_total", "MQS", "NML", "PSE", "TRI", "IRI", "TAI", "MEI", "LBI", "FRI", "CTS", "FG", "ESI", "BRC", "CEI", "LPT"
    };
    return index < ParameterCount ? names[index] : "";
}

// ============================================================================
// Formulas - Implementacja
// ============================================================================

Formulas::Formulas(double k_elastic, double patientMass, double sampleRate)
    : k_elastic_(std::isfinite(k_elastic) && k_elastic > 0.0 ? k_elastic : 0.0)
    , patient_mass_(std::isfinite(patientMass) && patientMass > 0.0 ? patientMass : 0.0)
    , sample_rate_(std::isfinite(sampleRate) && sampleRate > 0.0 ? sampleRate : 0.0)
{
}

std::vector<double> Formulas::extractForces(const std::vector<SensorSample>& samples) {
    std::vector<double> forces;
    forces.reserve(samples.size());
    for (const auto& s : samples) {
        if (s.isValid && std::isfinite(s.force))
            forces.push_back(s.force);
    }
    return forces;
}

std::vector<double> Formulas::extractTimes(const std::vector<SensorSample>& samples) {
    std::vector<double> times;
    times.reserve(samples.size());
    uint32_t baseTime = samples.empty() ? 0 : samples[0].timestamp;
    for (const auto& s : samples) {
        if (s.isValid) {
            times.push_back((s.timestamp - baseTime) / 1000.0);  // Konwersja na sekundy
        }
    }
    return times;
}

double Formulas::calculateDerivative(const std::vector<SensorSample>& samples, size_t index) const {
    if (index == 0 || index >= samples.size() - 1) return 0.0;
    const auto& before = samples[index - 1];
    const auto& current = samples[index];
    const auto& after = samples[index + 1];
    if (!before.isValid || !current.isValid || !after.isValid ||
        !std::isfinite(before.force) || !std::isfinite(after.force))
        return 0.0;

    const std::uint32_t deltaMs = after.timestamp - before.timestamp;
    if (deltaMs == 0 || deltaMs >= 0x80000000u) return 0.0;
    const double dt = static_cast<double>(deltaMs) / 1000.0;
    return (after.force - before.force) / dt;
}

double Formulas::calculateSecondDerivative(const std::vector<SensorSample>& samples, size_t index) const {
    if (index == 0 || index >= samples.size() - 1) return 0.0;
    const auto& before = samples[index - 1];
    const auto& current = samples[index];
    const auto& after = samples[index + 1];
    if (!before.isValid || !current.isValid || !after.isValid ||
        !std::isfinite(before.force) || !std::isfinite(current.force) ||
        !std::isfinite(after.force))
        return 0.0;

    const std::uint32_t leftMs = current.timestamp - before.timestamp;
    const std::uint32_t rightMs = after.timestamp - current.timestamp;
    if (leftMs == 0 || rightMs == 0 ||
        leftMs >= 0x80000000u || rightMs >= 0x80000000u)
        return 0.0;

    const double left = static_cast<double>(leftMs) / 1000.0;
    const double right = static_cast<double>(rightMs) / 1000.0;
    const double leftSlope = (current.force - before.force) / left;
    const double rightSlope = (after.force - current.force) / right;
    return 2.0 * (rightSlope - leftSlope) / (left + right);
}

// ==================== Kategoria 1: Parametry Siłowe ====================

double Formulas::calculatePeakForce(const std::vector<double>& forces) {
    if (forces.empty()) return 0.0;
    return *std::max_element(forces.begin(), forces.end());
}

double Formulas::calculateMeanForce(const std::vector<double>& forces) {
    if (forces.empty()) return 0.0;
    double sum = std::accumulate(forces.begin(), forces.end(), 0.0);
    return sum / forces.size();
}

double Formulas::calculateMinForce(const std::vector<double>& forces) {
    if (forces.empty()) return 0.0;
    return *std::min_element(forces.begin(), forces.end());
}

double Formulas::calculateForceRange(double peakForce, double minForce) {
    return peakForce - minForce;
}

double Formulas::calculateSetMeanForce(const std::vector<double>& repMeanForces) {
    return calculateMeanForce(repMeanForces);
}

double Formulas::calculateSetPeakForce(const std::vector<double>& repPeakForces) {
    return calculatePeakForce(repPeakForces);
}

double Formulas::calculateWork(const std::vector<SensorSample>& samples) const {
    if (samples.size() < 2 || !std::isfinite(k_elastic_) || k_elastic_ <= 0.0)
        return 0.0;
    double work = 0.0;
    for (size_t i = 0; i + 1 < samples.size(); ++i) {
        if (!samples[i].isValid || !samples[i + 1].isValid ||
            !std::isfinite(samples[i].force) || !std::isfinite(samples[i + 1].force))
            continue;
        const double dF = samples[i + 1].force - samples[i].force;
        // Hooke-law displacement is dx = dF/k. Trapezoidal integration
        // estimates each segment's work; absolute segment work counts both
        // loading and controlled unloading as mechanical work magnitude.
        const double meanForce =
            0.5 * (samples[i].force + samples[i + 1].force);
        work += std::abs(meanForce * dF) / k_elastic_;
    }
    return work;
}

double Formulas::calculateAvgWorkPerRep(double totalWork, int numReps) {
    return (numReps > 0) ? totalWork / numReps : 0.0;
}

namespace {
std::uint32_t usableForceIntervalMs(const SensorSample& a, const SensorSample& b) noexcept {
    if (!a.isValid || !b.isValid || !std::isfinite(a.force) || !std::isfinite(b.force))
        return 0;
    const std::uint32_t dt = b.timestamp - a.timestamp;
    return dt > 0 && dt <= Formulas::MaximumIntegratedSampleGapMs ? dt : 0;
}

bool completeForceTrace(const RepetitionData& rep) noexcept {
    const auto durationMs = rep.endTime - rep.startTime;
    return durationMs > 0 && durationMs < 0x80000000u && rep.samples.size() >= 2 &&
        rep.samples.front().timestamp == rep.startTime &&
        rep.samples.back().timestamp == rep.endTime &&
        Formulas::calculateForceIntervalCoverage(rep.samples) == 1.0;
}
} // namespace

double Formulas::calculateForceIntervalCoverage(const std::vector<SensorSample>& samples) noexcept {
    if (samples.size() < 2) return 0.0;
    const auto span = samples.back().timestamp - samples.front().timestamp;
    if (span == 0 || span >= 0x80000000u) return 0.0;
    std::uint64_t observed = 0;
    std::uint32_t previousEnd = 0;
    for (std::size_t i = 1; i < samples.size(); ++i) {
        const auto dt = usableForceIntervalMs(samples[i - 1], samples[i]);
        if (dt == 0) continue;
        const auto start = samples[i - 1].timestamp - samples.front().timestamp;
        const auto end = samples[i].timestamp - samples.front().timestamp;
        // Never double-count overlapping or ambiguous modular intervals.
        if (start < previousEnd || start >= end || end > span) return 0.0;
        observed += dt;
        previousEnd = end;
    }
    return static_cast<double>(observed) / static_cast<double>(span);
}

double Formulas::calculateImpulse(const std::vector<SensorSample>& samples) const {
    if (samples.size() < 2) return 0.0;

    // Integrate the measured force against each actual device timestamp.
    // A configured nominal sample rate is not a substitute for observed dt:
    // USB/serial buffering and dropped frames make the interval non-uniform.
    double impulse = 0.0;
    for (std::size_t i = 0; i + 1 < samples.size(); ++i) {
        const auto& current = samples[i];
        const auto& next = samples[i + 1];
        const auto deltaMs = usableForceIntervalMs(current, next);
        if (deltaMs == 0) continue;
        const double dt = static_cast<double>(deltaMs) / 1000.0;
        impulse += (0.5 * current.force + 0.5 * next.force) * dt;
    }
    return impulse;
}

double Formulas::calculateSetAvgImpulse(const std::vector<double>& repImpulses) {
    return calculateMeanForce(repImpulses);
}

// ==================== Kategoria 2: Parametry Czasowe ====================

double Formulas::calculateRepDuration(uint32_t startTime, uint32_t endTime) {
    const std::uint32_t delta = endTime - startTime;
    return (delta > 0 && delta < 0x80000000u)
        ? static_cast<double>(delta) / 1000.0 : 0.0;
}

double Formulas::calculateConcentricTime(uint32_t startTime, uint32_t peakTime) {
    const std::uint32_t delta = peakTime - startTime;
    return (delta > 0 && delta < 0x80000000u)
        ? static_cast<double>(delta) / 1000.0 : 0.0;
}

double Formulas::calculateEccentricTime(uint32_t peakTime, uint32_t endTime) {
    const std::uint32_t delta = endTime - peakTime;
    return (delta > 0 && delta < 0x80000000u)
        ? static_cast<double>(delta) / 1000.0 : 0.0;
}

double Formulas::calculateCERatio(double concTime, double eccTime) {
    return (eccTime > 0) ? concTime / eccTime : 0.0;
}

double Formulas::calculateInterRepRest(uint32_t prevEndTime, uint32_t nextStartTime) {
    const std::uint32_t delta = nextStartTime - prevEndTime;
    return (delta > 0 && delta < 0x80000000u)
        ? static_cast<double>(delta) / 1000.0 : 0.0;
}

double Formulas::calculateSetDuration(uint32_t startTime, uint32_t endTime) {
    const std::uint32_t delta = endTime - startTime;
    return (delta > 0 && delta < 0x80000000u)
        ? static_cast<double>(delta) / 1000.0 : 0.0;
}

double Formulas::calculateInterSetRest(uint32_t prevSetEnd, uint32_t nextSetStart) {
    const std::uint32_t delta = nextSetStart - prevSetEnd;
    return (delta > 0 && delta < 0x80000000u)
        ? static_cast<double>(delta) / 1000.0 : 0.0;
}

double Formulas::calculateAvgRepTime(const std::vector<double>& repTimes) {
    return calculateMeanForce(repTimes);
}

double Formulas::calculateVelocity(double forceRange, double repDuration) const {
    if (!std::isfinite(forceRange) || !std::isfinite(repDuration) ||
        !std::isfinite(k_elastic_) || k_elastic_ <= 0.0 || repDuration <= 0.0)
        return 0.0;
    return forceRange / (k_elastic_ * repDuration);
}

double Formulas::calculateRepFrequency(int numReps, double setDuration) {
    return (setDuration > 0) ? numReps / setDuration : 0.0;
}

// ==================== Kategoria 3: Parametry Mocy i Energii ====================

double Formulas::calculatePeakPower(double peakForce, const std::vector<SensorSample>& samples) const {
    if (samples.size() < 2 || !std::isfinite(peakForce) || peakForce < 0.0 ||
        !std::isfinite(k_elastic_) || k_elastic_ <= 0.0)
        return 0.0;

    // Estimate power on each measured interval using its mean force and
    // force-derived extension velocity. This keeps force and velocity
    // synchronous and also works for the minimum two-sample interval.
    double maxPower = 0.0;
    for (std::size_t i = 0; i + 1 < samples.size(); ++i) {
        const auto& current = samples[i];
        const auto& next = samples[i + 1];
        if (!current.isValid || !next.isValid ||
            !std::isfinite(current.force) || !std::isfinite(next.force) ||
            current.force < 0.0 || next.force < 0.0)
            continue;

        const std::uint32_t deltaMs = next.timestamp - current.timestamp;
        if (deltaMs == 0 || deltaMs >= 0x80000000u) continue;
        const double dt = static_cast<double>(deltaMs) / 1000.0;
        const double meanForce = 0.5 * (current.force + next.force);
        const double velocity = std::abs(next.force - current.force) /
                                (k_elastic_ * dt);
        const double intervalPower = meanForce * velocity;
        if (std::isfinite(intervalPower))
            maxPower = std::max(maxPower, intervalPower);
    }
    return maxPower;
}

double Formulas::calculateAvgPower(double work, double duration) {
    return (duration > 0) ? work / duration : 0.0;
}

double Formulas::calculateSetAvgPower(double totalWork, double setDuration) {
    return calculateAvgPower(totalWork, setDuration);
}

double Formulas::calculateTotalEnergy(const std::vector<double>& setWorks) {
    return std::accumulate(setWorks.begin(), setWorks.end(), 0.0);
}

double Formulas::calculateNormalizedPower(double power) const {
    return (std::isfinite(power) && std::isfinite(patient_mass_) && patient_mass_ > 0.0)
        ? power / patient_mass_ : 0.0;
}

double Formulas::calculateRFD(double peakForce, double startForce, double concTime) {
    return (concTime > 0) ? (peakForce - startForce) / concTime : 0.0;
}

double Formulas::calculateSetAvgRFD(const std::vector<double>& repRFDs) {
    return calculateMeanForce(repRFDs);
}

double Formulas::calculateMaxRFD(const std::vector<double>& repRFDs) {
    if (repRFDs.empty()) return 0.0;
    return *std::max_element(repRFDs.begin(), repRFDs.end());
}

double Formulas::calculateElasticEnergy(double peakForce) const {
    return (std::isfinite(peakForce) && std::isfinite(k_elastic_) && k_elastic_ > 0.0)
        ? (peakForce * peakForce) / (2.0 * k_elastic_) : 0.0;
}

double Formulas::calculateEfficiency(double work, double metabolicEstimate) const {
    return (metabolicEstimate > 0) ? (work / metabolicEstimate) * 100.0 : 0.0;
}

// ==================== Kategoria 4: Parametry Zmienności ====================

double Formulas::calculateStdDev(const std::vector<double>& values) {
    if (values.size() < 2) return 0.0;
    double mean = calculateMeanForce(values);
    double sqSum = 0.0;
    for (double v : values) {
        sqSum += (v - mean) * (v - mean);
    }
    return std::sqrt(sqSum / (values.size() - 1));
}

double Formulas::calculateCV(double stdDev, double mean) {
    return (mean > 0) ? (stdDev / mean) * 100.0 : 0.0;
}

double Formulas::calculateFatigueIndex(double firstPeak, double lastPeak) {
    return (firstPeak > 0) ? ((firstPeak - lastPeak) / firstPeak) * 100.0 : 0.0;
}

double Formulas::calculateInterSetFatigue(double firstSetPeak, double thirdSetPeak) {
    return calculateFatigueIndex(firstSetPeak, thirdSetPeak);
}

double Formulas::calculateMCI(double timeStdDev, double avgTime) {
    return (avgTime > 0) ? 1.0 - (timeStdDev / avgTime) : 0.0;
}

double Formulas::calculatePSI(double concTime, double eccTime) {
    return (eccTime > 0) ? std::abs(1.0 - (concTime / eccTime)) : 0.0;
}

double Formulas::calculateTimeVariance(const std::vector<double>& repTimes) {
    if (repTimes.size() < 2) return 0.0;
    double mean = calculateAvgRepTime(repTimes);
    double sqSum = 0.0;
    for (double t : repTimes) {
        sqSum += (t - mean) * (t - mean);
    }
    return sqSum / (repTimes.size() - 1);
}

double Formulas::calculateSmoothnessIndex(const std::vector<SensorSample>& samples) const {
    if (samples.size() < 3) return 0.0;
    double sum = 0.0;
    std::size_t validDerivatives = 0;
    for (size_t i = 1; i + 1 < samples.size(); ++i) {
        if (!samples[i - 1].isValid || !samples[i].isValid || !samples[i + 1].isValid)
            continue;
        const double derivative = calculateSecondDerivative(samples, i);
        if (!std::isfinite(derivative)) continue;
        sum += std::abs(derivative);
        ++validDerivatives;
    }
    return validDerivatives > 0 ? sum / static_cast<double>(validDerivatives) : 0.0;
}

double Formulas::calculateEntropy(const std::vector<double>& forces, int numBins) {
    // Bound the allocation independently of the caller-provided integer.
    constexpr int MaximumEntropyBins = 65536;
    if (numBins < 1 || numBins > MaximumEntropyBins)
        throw std::invalid_argument("Entropy bin count must be between 1 and 65536");
    if (!std::all_of(forces.begin(), forces.end(), [](double value) { return std::isfinite(value); }))
        throw std::invalid_argument("Entropy samples must be finite");
    if (forces.empty() || numBins == 1) return 0.0;

    const auto limits = std::minmax_element(forces.begin(), forces.end());
    const double minF = *limits.first;
    const double maxF = *limits.second;
    if (minF == maxF) return 0.0;

    // Avoid overflow for opposite-sign extreme finite samples, and avoid
    // underflow from dividing a subnormal range by the number of bins.
    const bool scale = !std::isfinite(maxF - minF);
    const double lower = scale ? minF * 0.5 : minF;
    const double upper = scale ? maxF * 0.5 : maxF;
    const double range = upper - lower;
    const auto bins = static_cast<std::size_t>(numBins);
    std::vector<std::size_t> histogram(bins, 0);
    for (double force : forces) {
        const double value = scale ? force * 0.5 : force;
        const double fraction = std::clamp((value - lower) / range, 0.0, 1.0);
        const auto bin = std::min(bins - 1, static_cast<std::size_t>(fraction * numBins));
        ++histogram[bin];
    }

    double entropy = 0.0;
    const double n = static_cast<double>(forces.size());
    for (std::size_t count : histogram) {
        if (count != 0) {
            const double probability = static_cast<double>(count) / n;
            entropy -= probability * std::log2(probability);
        }
    }
    return entropy;
}

double Formulas::calculateBPR(double restStdDev, double restMean) {
    return (restMean > 0) ? 1.0 / (1.0 + (restStdDev / restMean)) : 0.0;
}

// ==================== Kategoria 5: Parametry Postępu ====================

double Formulas::calculateGrandMeanForce(const std::vector<double>& setMeans) {
    return calculateMeanForce(setMeans);
}

double Formulas::calculateTotalImpulse(const std::vector<double>& repImpulses) {
    return std::accumulate(repImpulses.begin(), repImpulses.end(), 0.0);
}

double Formulas::calculateTrainingVolume(const std::vector<std::pair<double, double>>& repData) {
    double volume = 0.0;
    for (const auto& p : repData) {
        volume += p.first * p.second;  // F_mean * F_range
    }
    return volume;
}

double Formulas::calculateIntensity(double grandMean, double maxReference) {
    return (maxReference > 0) ? (grandMean / maxReference) * 100.0 : 0.0;
}

double Formulas::calculateDensity(int numSets, int numReps, double totalTime) {
    return (totalTime > 0) ? (numSets * numReps) / totalTime : 0.0;
}

double Formulas::calculateSEI(double work, double setDuration, double setMeanForce) {
    return (setDuration > 0 && setMeanForce > 0) ? work / (setDuration * setMeanForce) : 0.0;
}

double Formulas::calculateFMC(double thirdSetMean, double firstSetMean) {
    return (firstSetMean > 0) ? (thirdSetMean / firstSetMean) * 100.0 : 0.0;
}

double Formulas::calculateISI(double secondSetPeak, double firstSetPeak) {
    return (firstSetPeak > 0) ? ((secondSetPeak - firstSetPeak) / firstSetPeak) * 100.0 : 0.0;
}

namespace {
// Return whether there is an observed interval, even if measured TUT is zero.
bool observedTensionSeconds(const std::vector<SensorSample>& samples,
                            double thresholdFactor, double& seconds) noexcept {
    seconds = 0.0;
    if (!std::isfinite(thresholdFactor) || thresholdFactor < 0.0 || thresholdFactor > 1.0)
        return false;
    double peak = 0.0;
    for (const auto& sample : samples)
        if (sample.isValid && std::isfinite(sample.force))
            peak = std::max(peak, sample.force);
    if (peak <= 0.0) return false;
    const double threshold = peak * thresholdFactor;
    bool observed = false;
    for (std::size_t i = 1; i < samples.size(); ++i) {
        const auto& a = samples[i - 1];
        const auto& b = samples[i];
        const auto dt = usableForceIntervalMs(a, b);
        if (dt == 0) continue;
        observed = true;
        if (a.force > threshold && b.force > threshold)
            seconds += static_cast<double>(dt) / 1000.0;
    }
    return observed;
}
} // namespace

double Formulas::calculateAvgTUT(const std::vector<std::vector<SensorSample>>& repSamples,
                                  double thresholdFactor) const {
    double total = 0.0;
    std::size_t observedRepetitions = 0;
    for (const auto& samples : repSamples) {
        double seconds = 0.0;
        if (!observedTensionSeconds(samples, thresholdFactor, seconds)) continue;
        total += seconds;
        ++observedRepetitions;
    }
    return observedRepetitions != 0 ? total / observedRepetitions : 0.0;
}

double Formulas::calculateTotalTUT(const std::vector<std::vector<SensorSample>>& repSamples,
                                    double thresholdFactor) const {
    double total = 0.0;
    for (const auto& samples : repSamples) {
        double seconds = 0.0;
        if (observedTensionSeconds(samples, thresholdFactor, seconds)) total += seconds;
    }
    return total;
}

// ==================== Kategoria 6: Parametry Zaawansowane ====================

double Formulas::calculateMQS(double peakForce, double smoothness, double psi) {
    const double epsilon = 0.001;
    return peakForce / (smoothness * psi + epsilon);
}

double Formulas::calculateNML(double maxRFD, double forceStdDev, double setTime, int numReps) {
    return (numReps > 0) ? maxRFD * forceStdDev * (setTime / numReps) : 0.0;
}

double Formulas::calculatePSE(const std::vector<SensorSample>& samples) const {
    // A centered derivative needs three valid observations. Endpoints and
    // invalid triples are missing data, not measurements of zero slope.
    std::vector<double> derivatives;
    for (std::size_t i = 1; i + 1 < samples.size(); ++i) {
        const auto& a = samples[i - 1];
        const auto& b = samples[i];
        const auto& c = samples[i + 1];
        if (!a.isValid || !b.isValid || !c.isValid ||
            !std::isfinite(a.force) || !std::isfinite(b.force) || !std::isfinite(c.force))
            continue;
        const std::uint32_t left = b.timestamp - a.timestamp;
        const std::uint32_t right = c.timestamp - b.timestamp;
        if (left == 0 || right == 0 ||
            static_cast<std::uint64_t>(left) + right >= 0x80000000u)
            continue;
        const double derivative = std::abs(calculateDerivative(samples, i));
        if (std::isfinite(derivative)) derivatives.push_back(derivative);
    }
    // A variance estimate needs at least two observed derivatives.
    if (derivatives.size() < 2) return 0.0;
    const double mean = calculateMeanForce(derivatives);
    const double sd = calculateStdDev(derivatives);
    if (!std::isfinite(mean) || mean <= 0.0 || !std::isfinite(sd)) return 0.0;
    return 1.0 / (1.0 + sd / mean);
}

// ==================== Kategoria 6: Parametry Zaawansowane (54-60) ====================

double Formulas::calculateTRI(double currentSetPeak, double historicalPeak, double cvForce) {
    if (historicalPeak <= 0) return 0.0;
    double consistencyFactor = 1.0 - (cvForce / 100.0);
    if (consistencyFactor < 0) consistencyFactor = 0;
    return (currentSetPeak / historicalPeak) * consistencyFactor;
}

double Formulas::calculateIRI(double rfd, double peakForce, double concTime, double eccTime) {
    if (peakForce <= 0 || eccTime <= 0) return 0.0;
    return (rfd / peakForce) * (concTime / eccTime);
}

double Formulas::calculateTAI(double thirdSetPower, double firstSetPower, double interSetFatigue) {
    if (firstSetPower <= 0 || interSetFatigue <= 0) return 0.0;
    double powerChange = (thirdSetPower - firstSetPower) / firstSetPower;
    return powerChange * (1.0 / interSetFatigue);
}

double Formulas::calculateMEI(double work, double totalImpulse, double setMeanForce) {
    if (totalImpulse <= 0 || setMeanForce <= 0) return 0.0;
    return work / (totalImpulse * setMeanForce);
}

double Formulas::calculateLBI(double work1, double work2, double work3) {
    double avgWork = (work1 + work2 + work3) / 3.0;
    if (avgWork <= 0) return 0.0;
    double sumDiff = std::abs(work1 - work2) + std::abs(work2 - work3) + std::abs(work1 - work3);
    return 1.0 - (sumDiff / (3.0 * avgWork));
}

double Formulas::calculateFRI(double peakForce, double maxSensorForce) {
    if (maxSensorForce <= 0) return 0.0;
    return ((maxSensorForce - peakForce) / maxSensorForce) * 100.0;
}

double Formulas::calculateCTS(double grandMeanForce, double refForce, double cvForce,
                              double mci, double interSetFatigue,
                              double w1, double w2, double w3, double w4) {
    // All four weights must be finite, nonnegative and normalized.
    // The legacy scalar API returns zero for invalid input; callers requiring
    // clinical availability must validate their context independently.
    if (!std::isfinite(grandMeanForce) || !std::isfinite(refForce) || refForce <= 0.0 ||
        !std::isfinite(cvForce) || !std::isfinite(mci) || !std::isfinite(interSetFatigue))
        return 0.0;
    for (double weight : {w1, w2, w3, w4})
        if (!std::isfinite(weight) || weight < 0.0 || weight > 1.0) return 0.0;
    const double weightSum = w1 + w2 + w3 + w4;
    if (std::abs(weightSum - 1.0) > 1e-12) return 0.0;

    const double forceComponent = std::clamp(grandMeanForce / refForce, 0.0, 1.0);
    const double consistencyComponent = std::clamp(1.0 - cvForce / 100.0, 0.0, 1.0);
    const double mciComponent = std::clamp(mci, 0.0, 1.0);
    const double fatigueComponent = std::clamp(1.0 - interSetFatigue / 100.0, 0.0, 1.0);
    return std::clamp(w1 * forceComponent + w2 * consistencyComponent +
                      w3 * mciComponent + w4 * fatigueComponent, 0.0, 1.0);
}

// ==================== Kategoria 7: Parametry Dodatkowe (61-65) ====================

double Formulas::calculateFG(double fatigueIndex1, double fatigueIndex2, double fatigueIndex3) {
    return (fatigueIndex1 + fatigueIndex2 + fatigueIndex3) / 3.0;
}

double Formulas::calculateESI(double peakForce, double concTime) {
    return (concTime > 0) ? peakForce / concTime : 0.0;
}

double Formulas::calculateBRC(double minForce, double baselineForce) {
    return (baselineForce > 0) ? minForce / baselineForce : 0.0;
}

double Formulas::calculateCEI(const std::vector<SensorSample>& samples, double peakForce,
                               uint32_t peakTime, uint32_t endTime) const {
    const std::uint32_t eccentricDurationMs = endTime - peakTime;
    if (samples.size() < 2 || !std::isfinite(peakForce) || peakForce <= 0.0 ||
        eccentricDurationMs == 0 || eccentricDurationMs >= 0x80000000u)
        return 0.0;

    const double eccentricDurationSeconds =
        static_cast<double>(eccentricDurationMs) / 1000.0;
    double normalizedForceTime = 0.0;

    // Integrate only contiguous, valid sample pairs inside the eccentric phase.
    // Never let an invalid/NaN sample create a fabricated force contribution
    // or bridge a missing interval.
    for (std::size_t i = 0; i + 1 < samples.size(); ++i) {
        const auto& current = samples[i];
        const auto& next = samples[i + 1];
        if (!current.isValid || !next.isValid ||
            !std::isfinite(current.force) || !std::isfinite(next.force) ||
            current.force < 0.0 || next.force < 0.0)
            continue;

        // Compare offsets in the same bounded modular clock domain.
        const std::uint32_t fromPeak = current.timestamp - peakTime;
        const std::uint32_t toPeak = next.timestamp - peakTime;
        if (fromPeak >= toPeak || toPeak > eccentricDurationMs) continue;
        const std::uint32_t deltaMs = toPeak - fromPeak;

        const double dt = static_cast<double>(deltaMs) / 1000.0;
        const double meanNormalizedForce =
            0.5 * (current.force + next.force) / peakForce;
        normalizedForceTime += meanNormalizedForce * dt;
    }

    return normalizedForceTime / eccentricDurationSeconds;
}

double Formulas::calculateLPT(double currentCTS, double previousCTS) {
    if (previousCTS <= 0) return 0.0;
    return ((currentCTS - previousCTS) / previousCTS) * 100.0;
}

namespace {
// Redundant metadata must agree with the trace, within numeric round-trip
// tolerance. An equal-height plateau may have several legitimate peak times.
bool repetitionMetadataMatchesTrace(const RepetitionData& rep) {
    const auto duration = rep.endTime - rep.startTime;
    if (duration == 0 || duration >= 0x80000000u ||
        rep.peakTime - rep.startTime > duration ||
        !std::isfinite(rep.startForce) || !std::isfinite(rep.peakForce) ||
        !std::isfinite(rep.endForce))
        return false;
    const auto equalForce = [](double a, double b) {
        return std::abs(a - b) <= 1e-9 * std::max({1.0, std::abs(a), std::abs(b)});
    };
    bool startMatches = false, peakMatches = false, endMatches = false;
    double maximum = -std::numeric_limits<double>::infinity();
    for (const auto& sample : rep.samples) {
        if (!sample.isValid || !std::isfinite(sample.force)) continue;
        if (sample.timestamp - rep.startTime > duration) return false;
        maximum = std::max(maximum, sample.force);
        if (sample.timestamp == rep.startTime)
            startMatches = equalForce(sample.force, rep.startForce);
        if (sample.timestamp == rep.peakTime)
            peakMatches = equalForce(sample.force, rep.peakForce);
        if (sample.timestamp == rep.endTime)
            endMatches = equalForce(sample.force, rep.endForce);
    }
    return startMatches && peakMatches && endMatches &&
           std::isfinite(maximum) && equalForce(maximum, rep.peakForce);
}
} // namespace

BiomechanicalParams Formulas::calculateRepParams(const RepetitionData& rep) {
    BiomechanicalParams params;
    
    std::vector<double> forces = extractForces(rep.samples);
    if (forces.size() < 3) return params;
    if (!repetitionMetadataMatchesTrace(rep)) {
        params.availability.fill(ParameterAvailability::InvalidInput);
        return params;
    }
    bool hasPreviousTimestamp = false;
    std::uint32_t previousTimestamp = 0;
    for (const auto& sample : rep.samples) {
        if (!sample.isValid || !std::isfinite(sample.force)) continue;
        if (hasPreviousTimestamp) {
            const std::uint32_t delta = sample.timestamp - previousTimestamp;
            if (delta == 0 || delta >= 0x80000000u) {
                params.availability.fill(ParameterAvailability::InvalidInput);
                return params;
            }
        }
        previousTimestamp = sample.timestamp;
        hasPreviousTimestamp = true;
    }

    // Parametry siłowe
    params.F_peak = calculatePeakForce(forces);
    // Time-weighted mean force: sample-count averaging is biased when
    // serial delivery intervals are non-uniform.
    double forceTimeIntegral = 0.0;
    double validDurationSeconds = 0.0;
    for (std::size_t i = 0; i + 1 < rep.samples.size(); ++i) {
        const auto& current = rep.samples[i];
        const auto& next = rep.samples[i + 1];
        if (!current.isValid || !next.isValid ||
            !std::isfinite(current.force) || !std::isfinite(next.force))
            continue;
        const std::uint32_t deltaMs = next.timestamp - current.timestamp;
        if (deltaMs == 0 || deltaMs >= 0x80000000u) continue;
        const double dt = static_cast<double>(deltaMs) / 1000.0;
        forceTimeIntegral += 0.5 * (current.force + next.force) * dt;
        validDurationSeconds += dt;
    }
    params.F_mean = validDurationSeconds > 0.0
        ? forceTimeIntegral / validDurationSeconds : calculateMeanForce(forces);
    params.F_min = calculateMinForce(forces);
    params.F_range = calculateForceRange(params.F_peak, params.F_min);
    
    // Parametry czasowe
    params.T_rep = calculateRepDuration(rep.startTime, rep.endTime);
    params.T_conc = calculateConcentricTime(rep.startTime, rep.peakTime);
    params.T_ecc = calculateEccentricTime(rep.peakTime, rep.endTime);
    params.R_CE = calculateCERatio(params.T_conc, params.T_ecc);
    params.v_avg = 0.0;
    if (std::isfinite(k_elastic_) && k_elastic_ > 0.0 && params.T_rep > 0.0) {
        double totalForceTravel = 0.0;
        for (std::size_t i = 0; i + 1 < rep.samples.size(); ++i) {
            const auto& current = rep.samples[i];
            const auto& next = rep.samples[i + 1];
            if (!current.isValid || !next.isValid ||
                !std::isfinite(current.force) || !std::isfinite(next.force))
                continue;
            totalForceTravel += std::abs(next.force - current.force);
        }
        // Mean absolute extension velocity over the complete repetition path.
        params.v_avg = totalForceTravel / (k_elastic_ * params.T_rep);
    }
    
    // Praca i impuls
    params.W_total = calculateWork(rep.samples);
    params.I_impulse = calculateImpulse(rep.samples);
    
    // Moc
    params.P_peak = calculatePeakPower(params.F_peak, rep.samples);
    params.P_rep_avg = calculateAvgPower(params.W_total, params.T_rep);
    
    // RFD
    params.RFD = calculateRFD(params.F_peak, rep.startForce, params.T_conc);
    
    // Energia sprężysta
    params.E_elastic = calculateElasticEnergy(params.F_peak);
    
    // Zmienność (dla pojedynczego powtórzenia ograniczone)
    params.SI = calculateSmoothnessIndex(rep.samples);
    params.PSI = calculatePSI(params.T_conc, params.T_ecc);
    params.H_entropy = calculateEntropy(forces);
    
    // A single repetition can support these metrics directly. Values that
    // require calibrated mechanics or additional context remain unavailable.
    for (std::size_t index : {0u, 1u, 2u, 3u, 10u, 11u, 12u, 37u, 38u})
        params.setAvailability(index, ParameterAvailability::Available);
    if (completeForceTrace(rep) && std::isfinite(params.I_impulse))
        params.setAvailability(8, ParameterAvailability::Available);
    if (params.T_ecc > 0.0 && std::isfinite(params.R_CE) && std::isfinite(params.PSI)) {
        params.setAvailability(13, ParameterAvailability::Available);
        params.setAvailability(35, ParameterAvailability::Available);
    }
    if (params.T_conc > 0.0 && std::isfinite(rep.startForce) && std::isfinite(params.RFD))
        params.setAvailability(25, ParameterAvailability::Available);
    const bool hasElasticCalibration = std::isfinite(k_elastic_) && k_elastic_ > 0.0;
    const auto calibrationStatus = hasElasticCalibration
        ? ParameterAvailability::Available : ParameterAvailability::RequiresCalibration;
    for (std::size_t index : {6u, 18u, 20u, 21u, 28u})
        params.setAvailability(index, calibrationStatus);

    return params;
}

BiomechanicalParams Formulas::calculateAllParams(const SeriesData& series) {
    BiomechanicalParams params;
    
    if (series.reps.empty()) return params;

    const std::uint32_t setDurationMs = series.endTime - series.startTime;
    if (setDurationMs == 0 || setDurationMs >= 0x80000000u) {
        params.availability.fill(ParameterAvailability::InvalidInput);
        return params;
    }
    // Validate every repetition in the same bounded modular time domain.
    // The vector order is the acquisition order; touching boundaries are valid.
    std::uint32_t previousRepEndOffset = 0;
    for (const auto& rep : series.reps) {
        const std::uint32_t startOffset = rep.startTime - series.startTime;
        const std::uint32_t endOffset = rep.endTime - series.startTime;
        if (startOffset < previousRepEndOffset || startOffset >= endOffset ||
            endOffset > setDurationMs) {
            params.availability.fill(ParameterAvailability::InvalidInput);
            return params;
        }
        previousRepEndOffset = endOffset;
        const std::uint32_t durationMs = rep.endTime - rep.startTime;
        const std::uint32_t concentricMs = rep.peakTime - rep.startTime;
        const std::uint32_t eccentricMs = rep.endTime - rep.peakTime;
        const auto validSamples = std::count_if(
            rep.samples.begin(), rep.samples.end(),
            [](const SensorSample& sample) {
                return sample.isValid && std::isfinite(sample.force);
            });
        bool hasPreviousTimestamp = false;
        std::uint32_t previousTimestamp = 0;
        bool timestampsValid = true;
        for (const auto& sample : rep.samples) {
            if (!sample.isValid || !std::isfinite(sample.force)) continue;
            if (hasPreviousTimestamp) {
                const std::uint32_t delta = sample.timestamp - previousTimestamp;
                if (delta == 0 || delta >= 0x80000000u) {
                    timestampsValid = false;
                    break;
                }
            }
            previousTimestamp = sample.timestamp;
            hasPreviousTimestamp = true;
        }
        if (validSamples < 3 || durationMs == 0 || durationMs >= 0x80000000u ||
            concentricMs > durationMs || eccentricMs > durationMs || !timestampsValid ||
            !repetitionMetadataMatchesTrace(rep)) {
            params.availability.fill(ParameterAvailability::InvalidInput);
            return params;
        }
    }

    std::vector<double> repPeakForces;
    std::vector<double> repMeanForces;
    std::vector<double> repMinForces;
    std::vector<double> repImpulses;
    std::vector<double> repTimes;
    std::vector<double> repRFDs;
    std::vector<double> repPeakPowers;
    std::vector<double> repMeanVelocities;
    std::vector<std::vector<SensorSample>> allRepSamples;
    
    bool allImpulsesAvailable = true;
    bool allRfdAvailable = true;
    bool allEccentricPhasesAvailable = true;
    // Oblicz parametry dla każdego powtórzenia
    for (const auto& rep : series.reps) {
        BiomechanicalParams repParams = calculateRepParams(rep);
        allImpulsesAvailable &= repParams.availabilityAt(8) == ParameterAvailability::Available;
        allRfdAvailable &= repParams.availabilityAt(25) == ParameterAvailability::Available;
        allEccentricPhasesAvailable &= repParams.availabilityAt(35) == ParameterAvailability::Available;
        repPeakForces.push_back(repParams.F_peak);
        repMeanForces.push_back(repParams.F_mean);
        repMinForces.push_back(repParams.F_min);
        repImpulses.push_back(repParams.I_impulse);
        repTimes.push_back(repParams.T_rep);
        repRFDs.push_back(repParams.RFD);
        repPeakPowers.push_back(repParams.P_peak);
        repMeanVelocities.push_back(repParams.v_avg);
        allRepSamples.push_back(rep.samples);
        
        params.W_total += repParams.W_total;
    }
    
    // Średnie parametry siłowe serii
    params.F_set_mean = calculateSetMeanForce(repMeanForces);
    params.F_set_peak = calculateSetPeakForce(repPeakForces);
    params.F_peak = params.F_set_peak;  // Maksymalna z wszystkich
    params.F_mean = params.F_set_mean;
    params.F_min = *std::min_element(repMinForces.begin(), repMinForces.end());
    params.F_range = calculateForceRange(params.F_peak, params.F_min);
    
    // Praca średnia na powtórzenie
    params.W_rep_avg = calculateAvgWorkPerRep(params.W_total, series.reps.size());
    
    // Impuls średni
    params.I_set_avg = calculateSetAvgImpulse(repImpulses);
    params.I_impulse = params.I_set_avg;
    
    // Parametry czasowe serii
    params.T_set = calculateSetDuration(series.startTime, series.endTime);
    params.T_rep_avg = calculateAvgRepTime(repTimes);
    params.f_rep = calculateRepFrequency(series.reps.size(), params.T_set);
    // Set mean absolute velocity is the mean of each repetition's
    // measured force-path distance converted through the elastic constant.
    params.v_avg = calculateMeanForce(repMeanVelocities);

    double totalInterRepRest = 0.0;
    std::size_t interRepRestIntervals = 0;
    for (std::size_t i = 1; i < series.reps.size(); ++i) {
        const std::uint32_t restMs =
            series.reps[i].startTime - series.reps[i - 1].endTime;
        if (restMs > 0 && restMs < 0x80000000u) {
            totalInterRepRest += static_cast<double>(restMs) / 1000.0;
            ++interRepRestIntervals;
        }
    }
    if (interRepRestIntervals > 0)
        params.T_rest_rep = totalInterRepRest /
                            static_cast<double>(interRepRestIntervals);
    
    // Średni czas koncentryczny i ekscentryczny
    double totalConc = 0.0, totalEcc = 0.0;
    for (const auto& rep : series.reps) {
        totalConc += (rep.peakTime - rep.startTime) / 1000.0;
        totalEcc += (rep.endTime - rep.peakTime) / 1000.0;
    }
    params.T_conc = totalConc / series.reps.size();
    params.T_ecc = totalEcc / series.reps.size();
    params.R_CE = calculateCERatio(params.T_conc, params.T_ecc);
    
    // Moc
    params.P_set_avg = calculateSetAvgPower(params.W_total, params.T_set);
    params.P_rep_avg = calculateAvgPower(params.W_total / series.reps.size(), params.T_rep_avg);
    // W / (T * F) has dimensions of velocity (m/s), not a dimensionless score.
    params.SEI = calculateSEI(params.W_total, params.T_set, params.F_set_mean);
    params.P_peak = calculateSetPeakForce(repPeakPowers);
    
    // RFD
    params.RFD_set_avg = calculateSetAvgRFD(repRFDs);
    params.RFD_max = calculateMaxRFD(repRFDs);
    params.RFD = params.RFD_set_avg;
    
    // Energia
    params.E_total = params.W_total;  // Dla jednej serii
    params.E_elastic = calculateElasticEnergy(params.F_set_peak);
    params.P_norm = calculateNormalizedPower(params.P_set_avg);
    
    // Zmienność
    params.sigma_F = calculateStdDev(repMeanForces);
    params.CV_F = calculateCV(params.sigma_F, params.F_set_mean);
    params.FI_set = calculateFatigueIndex(repPeakForces.front(), repPeakForces.back());
    params.Var_T = calculateTimeVariance(repTimes);
    params.MCI = calculateMCI(std::sqrt(params.Var_T), params.T_rep_avg);
    
    // Średni SI i PSI
    double totalSI = 0.0, totalPSI = 0.0;
    for (const auto& rep : series.reps) {
        totalSI += calculateSmoothnessIndex(rep.samples);
        double tConc = (rep.peakTime - rep.startTime) / 1000.0;
        double tEcc = (rep.endTime - rep.peakTime) / 1000.0;
        totalPSI += calculatePSI(tConc, tEcc);
    }
    params.SI = totalSI / series.reps.size();
    params.PSI = totalPSI / series.reps.size();
    
    // Entropia ze wszystkich próbek
    std::vector<double> allForces;
    for (const auto& rep : series.reps) {
        auto forces = extractForces(rep.samples);
        allForces.insert(allForces.end(), forces.begin(), forces.end());
    }
    params.H_entropy = calculateEntropy(allForces);
    
    // Jakość ruchu
    params.MQS = calculateMQS(params.F_peak, params.SI, params.PSI);
    
    // Obciążenie neuromięśniowe
    params.NML = calculateNML(params.RFD_max, params.sigma_F, params.T_set, series.reps.size());
    
    // Stabilność postawy
    std::vector<SensorSample> allSamples;
    for (const auto& rep : series.reps) {
        allSamples.insert(allSamples.end(), rep.samples.begin(), rep.samples.end());
    }
    params.PSE = calculatePSE(allSamples);
    
    // Czas pod napięciem
    params.TUT_avg = calculateAvgTUT(allRepSamples);
    params.TUT_total = calculateTotalTUT(allRepSamples);

    // Historical readiness cannot be inferred from the current set.

    // 55. Wskaźnik Ryzyka Kontuzji (IRI) - średni dla serii
    double totalIRI = 0.0;
    for (const auto& rep : series.reps) {
        double rfd = calculateRFD(rep.peakForce, rep.startForce, 
                                  (rep.peakTime - rep.startTime) / 1000.0);
        double iri = calculateIRI(rfd, rep.peakForce,
                                  (rep.peakTime - rep.startTime) / 1000.0,
                                  (rep.endTime - rep.peakTime) / 1000.0);
        totalIRI += iri;
    }
    params.IRI = totalIRI / series.reps.size();

    // TAI requires at least three comparable sets.

    // 57. Wskaźnik Ekonomii Ruchu (MEI)
    params.MEI = calculateMEI(params.W_total, params.I_impulse * series.reps.size(), params.F_set_mean);

    // LBI requires three comparable sets.

    // FRI requires the configured, calibrated sensor force limit.

    // CTS requires a real reference force and inter-set fatigue context.

    // ==================== Kategoria 7: Parametry Dodatkowe (61-65) ====================

    // FG requires fatigue values from three separate sets.

    // 62. Indeks Eksplozywnej Siły (ESI) - średni dla serii
    double totalESI = 0.0;
    for (const auto& rep : series.reps) {
        double esi = calculateESI(rep.peakForce, (rep.peakTime - rep.startTime) / 1000.0);
        totalESI += esi;
    }
    params.ESI = totalESI / series.reps.size();

    // BRC requires a measured resting baseline before the exercise.

    // 64. Indeks Kontrolowanego Opuszczania (CEI) - średni dla serii
    double totalCEI = 0.0;
    bool allCeiAvailable = allEccentricPhasesAvailable;
    bool allIriInputsAvailable = allRfdAvailable && allEccentricPhasesAvailable;
    for (const auto& rep : series.reps) {
        const double cei = calculateCEI(rep.samples, rep.peakForce, rep.peakTime, rep.endTime);
        const bool positivePeak = std::isfinite(rep.peakForce) && rep.peakForce > 0.0;
        bool hasEccentricInterval = false;
        const std::uint32_t eccentricMs = rep.endTime - rep.peakTime;
        for (std::size_t i = 0; i + 1 < rep.samples.size(); ++i) {
            const auto& a = rep.samples[i];
            const auto& b = rep.samples[i + 1];
            const std::uint32_t fromPeak = a.timestamp - rep.peakTime;
            const std::uint32_t toPeak = b.timestamp - rep.peakTime;
            if (eccentricMs > 0 && eccentricMs < 0x80000000u &&
                a.isValid && b.isValid && std::isfinite(a.force) && std::isfinite(b.force) &&
                a.force >= 0.0 && b.force >= 0.0 &&
                fromPeak < toPeak && toPeak <= eccentricMs) {
                hasEccentricInterval = true;
                break;
            }
        }
        allCeiAvailable &= positivePeak && hasEccentricInterval && std::isfinite(cei);
        allIriInputsAvailable &= positivePeak;
        totalCEI += cei;
    }
    params.CEI = totalCEI / series.reps.size();

    // LPT requires a previous comparable session.


    // Explicitly mark only metrics backed by this set's inputs. A value left
    // at its reset value is not evidence that the measured quantity was zero.
    for (std::size_t index : {4u, 5u, 11u, 12u, 15u, 17u, 19u,
                              30u, 32u, 34u, 36u, 37u, 38u})
        params.setAvailability(index, ParameterAvailability::Available);
    if (allImpulsesAvailable && std::isfinite(params.TUT_avg) && std::isfinite(params.TUT_total)) {
        params.setAvailability(48, ParameterAvailability::Available);
        params.setAvailability(49, ParameterAvailability::Available);
    }
    if (allImpulsesAvailable && std::isfinite(params.I_set_avg)) {
        params.setAvailability(8, ParameterAvailability::Available);
        params.setAvailability(9, ParameterAvailability::Available);
    }
    if (allEccentricPhasesAvailable && std::isfinite(params.R_CE) && std::isfinite(params.PSI)) {
        params.setAvailability(13, ParameterAvailability::Available);
        params.setAvailability(35, ParameterAvailability::Available);
        if (std::isfinite(params.MQS)) params.setAvailability(50, ParameterAvailability::Available);
    }
    if (allRfdAvailable && std::isfinite(params.RFD_set_avg) && std::isfinite(params.RFD_max)) {
        for (std::size_t index : {25u, 26u, 27u})
            params.setAvailability(index, ParameterAvailability::Available);
        if (std::isfinite(params.NML)) params.setAvailability(51, ParameterAvailability::Available);
        if (std::isfinite(params.ESI)) params.setAvailability(61, ParameterAvailability::Available);
    }
    if (series.reps.size() >= 2 && params.F_set_mean > 0.0 &&
        std::isfinite(params.F_set_mean) && std::isfinite(params.CV_F))
        params.setAvailability(31, ParameterAvailability::Available);
    if (allIriInputsAvailable && std::isfinite(params.IRI))
        params.setAvailability(54, ParameterAvailability::Available);
    if (allCeiAvailable && std::isfinite(params.CEI))
        params.setAvailability(63, ParameterAvailability::Available);

    // Mechanics-derived values are unavailable until the elastic system is calibrated.
    const bool hasElasticCalibration = std::isfinite(k_elastic_) && k_elastic_ > 0.0;
    const bool hasPatientMass = std::isfinite(patient_mass_) && patient_mass_ > 0.0;
    const auto elasticStatus = hasElasticCalibration
        ? ParameterAvailability::Available : ParameterAvailability::RequiresCalibration;
    for (std::size_t index : {6u, 7u, 20u, 21u, 22u, 23u, 28u})
        params.setAvailability(index, elasticStatus);
    params.setAvailability(56, !hasElasticCalibration ? ParameterAvailability::RequiresCalibration
        : (allImpulsesAvailable && params.I_impulse > 0.0 && params.F_set_mean > 0.0 &&
           std::isfinite(params.MEI) ? ParameterAvailability::Available
                                     : ParameterAvailability::InsufficientData));
    params.setAvailability(0, ParameterAvailability::Available);
    params.setAvailability(1, ParameterAvailability::Available);
    params.setAvailability(2, ParameterAvailability::Available);
    params.setAvailability(3, ParameterAvailability::Available);
    params.setAvailability(18, elasticStatus);
    params.setAvailability(24, hasElasticCalibration && hasPatientMass
        ? ParameterAvailability::Available : ParameterAvailability::RequiresCalibration);
    params.setAvailability(45, hasElasticCalibration && params.T_set > 0.0 &&
        params.F_set_mean > 0.0
        ? ParameterAvailability::Available
        : (hasElasticCalibration ? ParameterAvailability::InsufficientData
                                 : ParameterAvailability::RequiresCalibration));

    // Explicit external dependencies; do not fabricate proxy values.
    params.setAvailability(14, interRepRestIntervals > 0
        ? ParameterAvailability::Available : ParameterAvailability::InsufficientData);
    params.setAvailability(16, ParameterAvailability::InsufficientData);
    params.setAvailability(29, ParameterAvailability::RequiresAdditionalSensor);
    params.setAvailability(33, ParameterAvailability::InsufficientData);
    params.setAvailability(39, ParameterAvailability::RequiresAdditionalSensor);
    params.setAvailability(40, ParameterAvailability::InsufficientData);
    params.setAvailability(41, ParameterAvailability::InsufficientData);
    params.setAvailability(42, ParameterAvailability::InsufficientData);
    params.setAvailability(43, ParameterAvailability::RequiresCalibration);
    params.setAvailability(44, ParameterAvailability::InsufficientData);
    params.setAvailability(46, ParameterAvailability::InsufficientData);
    params.setAvailability(47, ParameterAvailability::InsufficientData);
    params.setAvailability(52, ParameterAvailability::RequiresAdditionalSensor);
    params.setAvailability(53, ParameterAvailability::RequiresHistory);
    params.setAvailability(55, ParameterAvailability::RequiresHistory);
    params.setAvailability(57, ParameterAvailability::InsufficientData);
    params.setAvailability(58, ParameterAvailability::RequiresCalibration);
    params.setAvailability(59, ParameterAvailability::RequiresHistory);
    params.setAvailability(60, ParameterAvailability::InsufficientData);
    // BRC needs a measured resting baseline, not an elastic-constant calibration.
    params.setAvailability(62, ParameterAvailability::RequiresHistory);
    params.setAvailability(64, ParameterAvailability::RequiresHistory);
    return params;

}

BiomechanicalParams Formulas::calculateSessionParams(const std::vector<SeriesData>& inputSeries) {
    BiomechanicalParams result;
    if (inputSeries.empty()) return result;

    std::vector<const SeriesData*> ordered;
    ordered.reserve(inputSeries.size());
    for (const auto& series : inputSeries) {
        if (series.reps.empty()) continue;
        ordered.push_back(&series);
    }
    std::sort(ordered.begin(), ordered.end(),
              [](const SeriesData* a, const SeriesData* b) {
                  return a->seriesNumber < b->seriesNumber;
              });
    if (ordered.empty()) return result;

    std::vector<BiomechanicalParams> setResults;
    setResults.reserve(ordered.size());
    std::size_t totalReps = 0;
    double weightedMeanForce = 0.0;
    double totalImpulse = 0.0;
    bool allImpulsesAvailable = true;
    std::vector<std::pair<double, double>> repForceRanges;
    std::vector<double> fatigueIndices;
    std::vector<double> setWorks;
    std::vector<double> setPowers;
    std::uint32_t firstStart = ordered.front()->startTime;
    std::uint32_t previousEnd = ordered.front()->endTime;
    double totalSetRestSeconds = 0.0;
    std::size_t setRestIntervals = 0;

    for (std::size_t setIndex = 0; setIndex < ordered.size(); ++setIndex) {
        const SeriesData& set = *ordered[setIndex];
        const std::uint32_t startOffset = set.startTime - firstStart;
        const std::uint32_t endOffset = set.endTime - firstStart;
        // A session must occupy one unambiguous half-range of the device
        // clock. Distinct series IDs and non-overlap are prerequisites for density.
        if (startOffset >= endOffset || endOffset >= 0x80000000u ||
            (setIndex > 0 &&
             (set.seriesNumber == ordered[setIndex - 1]->seriesNumber ||
              startOffset < previousEnd - firstStart))) {
            result.availability.fill(ParameterAvailability::InvalidInput);
            return result;
        }
        const BiomechanicalParams setParams = calculateAllParams(set);
        for (std::size_t metric = 0; metric < BiomechanicalParams::ParameterCount; ++metric) {
            if (setParams.availabilityAt(metric) == ParameterAvailability::InvalidInput) {
                result.availability.fill(ParameterAvailability::InvalidInput);
                return result;
            }
        }
        setResults.push_back(setParams);
        const std::size_t repsInSet = set.reps.size();
        totalReps += repsInSet;
        if (setParams.availabilityAt(4) == ParameterAvailability::Available) {
            weightedMeanForce += setParams.F_set_mean * static_cast<double>(repsInSet);
        }
        for (const auto& rep : set.reps) {
            const auto repParams = calculateRepParams(rep);
            allImpulsesAvailable &= repParams.availabilityAt(8) == ParameterAvailability::Available;
            totalImpulse += repParams.I_impulse;
            repForceRanges.emplace_back(repParams.F_mean, repParams.F_range);
        }
        fatigueIndices.push_back(setParams.FI_set);
        setWorks.push_back(setParams.W_total);
        setPowers.push_back(setParams.P_set_avg);

        if (setIndex > 0) {
            const std::uint32_t restMs = set.startTime - previousEnd;
            if (restMs < 0x80000000u) {
                totalSetRestSeconds += static_cast<double>(restMs) / 1000.0;
                ++setRestIntervals;
            }
        }
        previousEnd = set.endTime;
    }

    if (totalReps > 0) {
        result.F_grand_mean = weightedMeanForce / static_cast<double>(totalReps);
        result.I_total = totalImpulse;
        result.V_training = calculateTrainingVolume(repForceRanges);
        result.setAvailability(40, ParameterAvailability::Available);
        if (allImpulsesAvailable && std::isfinite(totalImpulse))
            result.setAvailability(41, ParameterAvailability::Available);
        result.setAvailability(42, ParameterAvailability::Available);
    }

    const std::uint32_t totalDurationMs = previousEnd - firstStart;
    if (totalDurationMs > 0 && totalDurationMs < 0x80000000u) {
        result.D_training = static_cast<double>(totalReps) /
                            (static_cast<double>(totalDurationMs) / 1000.0);
        result.setAvailability(44, ParameterAvailability::Available);
    }
    if (setRestIntervals > 0) {
        result.T_rest_set = totalSetRestSeconds / static_cast<double>(setRestIntervals);
        result.setAvailability(16, ParameterAvailability::Available);
    }

    if (setResults.size() >= 2) {
        const double firstPeak = setResults.front().F_set_peak;
        const double lastPeak = setResults.back().F_set_peak;
        if (firstPeak > 0.0) {
            result.FI_inter = ((firstPeak - lastPeak) / firstPeak) * 100.0;
            result.setAvailability(33, ParameterAvailability::Available);
        }

        const double secondSetPeak = setResults[1].F_set_peak;
        if (firstPeak > 0.0) {
            result.ISI = calculateISI(secondSetPeak, firstPeak);
            result.setAvailability(47, ParameterAvailability::Available);
        }
    }

    if (setResults.size() >= 3) {
        const double firstSetMean = setResults.front().F_set_mean;
        const double thirdSetMean = setResults[2].F_set_mean;
        if (firstSetMean > 0.0) {
            result.FMC = calculateFMC(thirdSetMean, firstSetMean);
            result.setAvailability(46, ParameterAvailability::Available);
        }
        result.FG = calculateFG(fatigueIndices[0], fatigueIndices[1], fatigueIndices[2]);
        result.setAvailability(60, ParameterAvailability::Available);

        const bool allWorkAvailable = std::all_of(
            setResults.begin(), setResults.begin() + 3,
            [](const BiomechanicalParams& p) {
                return p.availabilityAt(6) == ParameterAvailability::Available;
            });
        if (allWorkAvailable) {
            result.LBI = calculateLBI(setWorks[0], setWorks[1], setWorks[2]);
            result.setAvailability(57, ParameterAvailability::Available);
        } else {
            result.setAvailability(57, ParameterAvailability::RequiresCalibration);
        }

        const bool allPowerAvailable = std::all_of(
            setResults.begin(), setResults.begin() + 3,
            [](const BiomechanicalParams& p) {
                return p.availabilityAt(22) == ParameterAvailability::Available;
            });
        // TAI uses the first and third series in both its numerator and
        // fatigue term. FI_inter remains the first-to-last session metric.
        const double firstPeak = setResults.front().F_set_peak;
        const double thirdPeak = setResults[2].F_set_peak;
        const double firstToThirdFatigue =
            firstPeak > 0.0 ? calculateFatigueIndex(firstPeak, thirdPeak) : 0.0;
        if (allPowerAvailable && setPowers[0] > 0.0 &&
            std::isfinite(setPowers[0]) && std::isfinite(setPowers[2]) &&
            std::isfinite(firstToThirdFatigue) && firstToThirdFatigue > 0.0) {
            const double adaptation = calculateTAI(setPowers[2], setPowers[0], firstToThirdFatigue);
            if (std::isfinite(adaptation)) {
                result.TAI = adaptation;
                result.setAvailability(55, ParameterAvailability::Available);
            }
        } else if (!allPowerAvailable) {
            result.setAvailability(55, ParameterAvailability::RequiresCalibration);
        }
    }
    return result;
}

