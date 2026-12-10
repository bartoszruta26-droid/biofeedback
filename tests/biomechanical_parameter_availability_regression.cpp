#include "formulas.hpp"

#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cstdlib>
#include <limits>
#include <stdexcept>
#include <cmath>
#include <iostream>
#include <set>
#include <string>
#include <vector>

namespace {
bool near(double actual, double expected, double tolerance = 1e-9)
{
    return std::abs(actual - expected) <= tolerance;
}
}

int main()
{
    // BF-RPI-C12: preserve all 65 distinct values and reset availability.
    static_assert(BiomechanicalParams::ParameterCount == 65);
    BiomechanicalParams mapped;
    std::array<double, BiomechanicalParams::ParameterCount> fixture{};
    for (std::size_t i = 0; i < fixture.size(); ++i)
        fixture[i] = static_cast<double>(i) - 31.25;
    mapped.assignValues(fixture);
    assert(mapped.values() == fixture);
    for (std::size_t i = 0; i < fixture.size(); ++i)
        mapped.setAvailability(i, ParameterAvailability::Available);
    for (const auto invalid : {fixture.size(), std::numeric_limits<std::size_t>::max()}) {
        mapped.setAvailability(invalid, ParameterAvailability::Available);
        assert(mapped.availabilityAt(invalid) == ParameterAvailability::InvalidInput);
        assert(std::string(BiomechanicalParams::parameterName(invalid)).empty());
        assert(std::string(BiomechanicalParams::parameterUnit(invalid)).empty());
    }
    mapped.reset();
    for (std::size_t i = 0; i < fixture.size(); ++i) {
        assert(mapped.values()[i] == 0.0);
        assert(mapped.availabilityAt(i) == ParameterAvailability::InsufficientData);
    }

    Formulas formulas(100.0, 70.0, 100.0);

    // BF-043/044/045/046: retain the formula values and label their actual dimensions.
    assert(std::string(BiomechanicalParams::parameterUnit(51)) == "N²");
    assert(std::string(BiomechanicalParams::parameterUnit(54)) == "1/s");
    assert(std::string(BiomechanicalParams::parameterUnit(56)) == "m/(N·s)");
    assert(std::string(BiomechanicalParams::parameterUnit(61)) == "N/s");
    assert(near(Formulas::calculateNML(10.0, 3.0, 6.0, 2), 90.0));
    assert(near(Formulas::calculateIRI(10.0, 5.0, 2.0, 1.0), 4.0));
    assert(near(Formulas::calculateMEI(20.0, 10.0, 2.0), 1.0));
    assert(near(Formulas::calculateESI(20.0, 2.0), 10.0));

    // BF-053: a bounded composite must not accept invalid weights or nonfinite inputs.
    assert(near(Formulas::calculateCTS(100.0, 100.0, 0.0, 1.0, 0.0), 1.0));
    assert(near(Formulas::calculateCTS(-100.0, 100.0, 0.0, 1.0, 0.0), 0.75));
    assert(near(Formulas::calculateCTS(200.0, 100.0, -20.0, 2.0, -20.0), 1.0));
    assert(near(Formulas::calculateCTS(100.0, 100.0, 0.0, 1.0, 0.0,
                                      1.0, 1.0, 1.0, 1.0), 0.0));
    assert(near(Formulas::calculateCTS(100.0, 100.0, 0.0, 1.0, 0.0,
                                      -0.25, 0.75, 0.25, 0.25), 0.0));
    assert(near(Formulas::calculateCTS(100.0, 100.0, 0.0,
                  std::numeric_limits<double>::quiet_NaN(), 0.0), 0.0));
    assert(near(Formulas::calculateCTS(100.0, std::numeric_limits<double>::infinity(),
                                      0.0, 1.0, 0.0), 0.0));

    // BF-054: these are signed indices; negative is not missing or a [0,1] score.
    assert(near(Formulas::calculateMCI(2.0, 1.0), -1.0));
    assert(near(Formulas::calculateLBI(0.0, 0.0, 30.0), -1.0));

    // BF-050: missing derivatives are not measured zero derivatives.
    const std::vector<SensorSample> linear{
        SensorSample(0, 0), SensorSample(100, 10),
        SensorSample(200, 20), SensorSample(300, 30)};
    assert(near(formulas.calculatePSE(linear), 1.0));
    const std::vector<SensorSample> separated{
        SensorSample(0, 0), SensorSample(100, 10), SensorSample(200, 20),
        SensorSample(), SensorSample(400, 40), SensorSample(500, 50),
        SensorSample(600, 60)};
    assert(near(formulas.calculatePSE(separated), 1.0));
    auto nanCenter = linear;
    nanCenter[1].force = std::numeric_limits<double>::quiet_NaN();
    assert(near(formulas.calculatePSE(nanCenter), 0.0));
    const std::vector<SensorSample> actualZero{
        SensorSample(0, 0), SensorSample(100, 0),
        SensorSample(200, 0), SensorSample(300, 10)};
    assert(near(formulas.calculatePSE(actualZero), 1.0 / (1.0 + std::sqrt(2.0))));
    const std::vector<SensorSample> oneDerivative{
        SensorSample(0, 0), SensorSample(100, 10), SensorSample(200, 20)};
    assert(near(formulas.calculatePSE(oneDerivative), 0.0));

    // BF-062/063: definitions explicitly distinguish the nonclinical proxy
    // and the requirement for an independent posture sensor.
    assert(std::string(BiomechanicalParams::parameterDefinition(54)).find("heurystyczny") != std::string::npos);
    assert(std::string(BiomechanicalParams::parameterDefinition(52)).find("dodatkowego czujnika") != std::string::npos);

    // BF-047: reject malformed entropy inputs before allocation/indexing.
    // Constant data intentionally exercises the old early-return path safely.
    const auto rejectsEntropy = [](const std::vector<double>& values, int bins) {
        try {
            (void)Formulas::calculateEntropy(values, bins);
        } catch (const std::invalid_argument&) {
            return true;
        }
        return false;
    };
    if (!rejectsEntropy({1.0, 1.0}, 0) ||
        !rejectsEntropy({1.0, 1.0}, -1) ||
        !rejectsEntropy({1.0, 1.0}, 65537) ||
        !rejectsEntropy({std::numeric_limits<double>::quiet_NaN(), 1.0}, 10) ||
        !rejectsEntropy({1.0, std::numeric_limits<double>::infinity()}, 10))
        std::abort();
    if (!near(Formulas::calculateEntropy({0.0, 1.0}, 2), 1.0) ||
        !near(Formulas::calculateEntropy({1.0, 1.0}, 2), 0.0) ||
        !near(Formulas::calculateEntropy({}, 2), 0.0) ||
        !near(Formulas::calculateEntropy({0.0, 1.0}, 1), 0.0) ||
        !near(Formulas::calculateEntropy({-std::numeric_limits<double>::max(),
                                          std::numeric_limits<double>::max()}, 2), 1.0) ||
        !near(Formulas::calculateEntropy({0.0, std::numeric_limits<double>::denorm_min()}, 2), 1.0))
        std::abort();


    // Non-uniform intervals: trapezoidal integral is 1.5 + 4.0 = 5.5 N*s.
    const std::vector<SensorSample> irregular{
        SensorSample(0, 10.0),
        SensorSample(100, 20.0),
        SensorSample(300, 20.0)
    };
    assert(near(formulas.calculateImpulse(irregular), 5.5));

    // Invalid and out-of-order segments must not contribute to the integral.
    const std::vector<SensorSample> invalid{
        SensorSample(0, 10.0),
        SensorSample(100, 20.0),
        SensorSample(),
        SensorSample(200, 40.0)
    };
    assert(near(formulas.calculateImpulse(invalid), 1.5));

    // Device uint32 timestamp wrap is valid for a short interval.
    const std::vector<SensorSample> wrapped{
        SensorSample(0xfffffff0u, 10.0),
        SensorSample(0x00000010u, 10.0)
    };
    assert(near(formulas.calculateImpulse(wrapped), 0.32));
    assert(near(Formulas::calculateRepDuration(0xfffffff0u, 0x00000010u), 0.032));
    assert(near(Formulas::calculateInterRepRest(0xfffffff0u, 0x00000010u), 0.032));
    assert(near(Formulas::calculateRepDuration(200u, 100u), 0.0));

    BiomechanicalParams empty;
    assert(empty.availabilityAt(0) == ParameterAvailability::InsufficientData);
    assert(std::string(BiomechanicalParams::parameterName(0)) == "F_peak");
    assert(std::string(BiomechanicalParams::parameterName(64)) == "LPT");
    assert(std::string(BiomechanicalParams::parameterUnit(0)) == "N");
    assert(std::string(BiomechanicalParams::parameterUnit(65)).empty());
    assert(std::string(BiomechanicalParams::parameterName(65)).empty());

    // BF-052: classification is a stable contract for all 65 names, not
    // just the presence of a label in the presentation source.
    const std::set<std::string> elasticModelNames{
        "W_total", "W_rep_avg", "v_avg", "P_peak", "P_rep_avg",
        "P_set_avg", "E_total", "P_norm", "E_elastic", "SEI",
        "TAI", "MEI", "LBI"
    };
    for (std::size_t i = 0; i < BiomechanicalParams::ParameterCount; ++i) {
        const bool expected = elasticModelNames.count(BiomechanicalParams::parameterName(i)) != 0;
        if (BiomechanicalParams::isElasticModelDerived(i) != expected)
            std::abort();
    }
    if (BiomechanicalParams::isElasticModelDerived(BiomechanicalParams::ParameterCount) ||
        BiomechanicalParams::isElasticModelDerived(std::numeric_limits<std::size_t>::max()))
        std::abort();

    std::set<std::string> names;
    for (std::size_t i = 0; i < BiomechanicalParams::ParameterCount; ++i) {
        const std::string name = BiomechanicalParams::parameterName(i);
        assert(!name.empty());
        assert(names.insert(name).second);
        assert(std::string(BiomechanicalParams::parameterUnit(i)).size() > 0);
    }

    SeriesData series;
    series.seriesNumber = 1;
    series.startTime = 0;
    series.endTime = 450;

    RepetitionData first;
    first.repNumber = 1;
    first.startTime = 0;
    first.peakTime = 100;
    first.endTime = 200;
    first.startForce = 0.0;
    first.peakForce = 20.0;
    first.endForce = 0.0;
    first.samples = {
        SensorSample(0, 0.0),
        SensorSample(100, 20.0),
        SensorSample(200, 0.0)
    };

    RepetitionData second;
    second.repNumber = 2;
    second.startTime = 250;
    second.peakTime = 350;
    second.endTime = 450;
    second.startForce = 0.0;
    second.peakForce = 25.0;
    second.endForce = 0.0;
    second.samples = {
        SensorSample(250, 0.0),
        SensorSample(350, 25.0),
        SensorSample(450, 0.0)
    };

    RepetitionData irregularRep = first;
    irregularRep.endTime = 300;
    irregularRep.samples = {
        SensorSample(0, 0.0),
        SensorSample(100, 20.0),
        SensorSample(300, 0.0)
    };
    const BiomechanicalParams irregularResult =
        formulas.calculateRepParams(irregularRep);
    // Time-weighted mean for the non-uniform 0/100/300 ms samples:
    // (1 + 2) N*s / 0.3 s = 10 N, not the sample-count mean 6.67 N.
    assert(near(irregularResult.F_mean, 10.0));

    const BiomechanicalParams repetitionResult = formulas.calculateRepParams(first);
    // Total absolute spring work for 0 -> 20 -> 0 N at k=100 N/m:
    // 2 J loading + 2 J unloading = 4 J.
    assert(near(repetitionResult.W_total, 4.0));

    RepetitionData powerRep;
    powerRep.startTime = 0;
    powerRep.peakTime = 200;
    powerRep.endTime = 400;
    powerRep.startForce = 0.0;
    powerRep.peakForce = 20.0;
    powerRep.endForce = 20.0;
    powerRep.samples = {
        SensorSample(0, 0.0),
        SensorSample(100, 10.0),
        SensorSample(200, 20.0),
        SensorSample(300, 20.0),
        SensorSample(400, 20.0)
    };
    const BiomechanicalParams powerResult = formulas.calculateRepParams(powerRep);
    // Mean absolute extension speed = 20 N / (100 N/m * 0.4 s) = 0.5 m/s.
    assert(near(powerResult.v_avg, 0.5));
    // Interval power peaks at mean force 15 N * 1 m/s = 15 W.
    // A peak-force * peak-velocity shortcut would incorrectly report 20 W.
    assert(near(powerResult.P_peak, 15.0));

    SensorSample invalidEccentricSample(175, 1000.0);
    invalidEccentricSample.isValid = false;
    const std::vector<SensorSample> eccentricWithGap{
        SensorSample(100, 20.0),
        invalidEccentricSample,
        SensorSample(200, 10.0),
        SensorSample(250, 0.0)
    };
    // The invalid interval is excluded; only the final valid 200-250 ms
    // segment contributes to the eccentric integral.
    assert(near(formulas.calculateCEI(eccentricWithGap, 20.0, 100, 250),
                (0.25 * 0.05) / 0.15));
    // BF-049: the eccentric phase can span uint32 clock rollover.
    const std::vector<SensorSample> wrappedEccentric{
        SensorSample(0xffffff80u, 0.0),
        SensorSample(0xfffffff0u, 20.0),
        SensorSample(0u, 10.0),
        SensorSample(0x10u, 0.0)
    };
    RepetitionData wrappedRep = first;
    wrappedRep.startTime = 0xffffff80u;
    wrappedRep.peakTime = 0xfffffff0u;
    wrappedRep.endTime = 0x10u;
    wrappedRep.samples = wrappedEccentric;
    SeriesData wrappedSet = series;
    wrappedSet.startTime = wrappedRep.startTime;
    wrappedSet.endTime = wrappedRep.endTime;
    wrappedSet.reps = {wrappedRep};
    const auto wrappedResult = formulas.calculateAllParams(wrappedSet);
    if (!near(formulas.calculateCEI(wrappedEccentric, 20.0, wrappedRep.peakTime, wrappedRep.endTime), 0.5) ||
        wrappedResult.availabilityAt(63) != ParameterAvailability::Available ||
        !near(wrappedResult.CEI, 0.5)) {
        std::cerr << "BF-049: eccentric rollover integral or availability incorrect\n";
        std::abort();
    }

    assert(repetitionResult.availabilityAt(0) == ParameterAvailability::Available);
    assert(repetitionResult.availabilityAt(20) == ParameterAvailability::Available);
    assert(repetitionResult.availabilityAt(64) == ParameterAvailability::InsufficientData);

    // BF-057: zero is a measured value only when the metric is defined.
    const auto available = ParameterAvailability::Available;
    const auto insufficient = ParameterAvailability::InsufficientData;
    assert(repetitionResult.availabilityAt(8) == available);
    assert(near(repetitionResult.I_impulse, 2.0));
    assert(repetitionResult.availabilityAt(13) == available);
    assert(repetitionResult.availabilityAt(25) == available);
    assert(repetitionResult.availabilityAt(35) == available);
    assert(near(repetitionResult.PSI, 0.0));

    // BF-061: inconsistent redundant metadata must not advertise phase metrics.
    for (int field = 0; field < 4; ++field) {
        auto malformed = first;
        if (field == 0) malformed.startForce = 99.0;
        if (field == 1) malformed.peakForce = 99.0;
        if (field == 2) malformed.peakTime = 50;
        if (field == 3) malformed.endForce = std::numeric_limits<double>::quiet_NaN();
        const auto invalidRep = formulas.calculateRepParams(malformed);
        assert(invalidRep.availabilityAt(25) == ParameterAvailability::InvalidInput);
        auto malformedSet = series;
        malformedSet.reps = {malformed, second};
        const auto invalidSet = formulas.calculateAllParams(malformedSet);
        for (std::size_t index : {25u, 54u, 61u, 63u})
            assert(invalidSet.availabilityAt(index) == ParameterAvailability::InvalidInput);
    }

    RepetitionData noEcc = first;
    noEcc.peakTime = noEcc.endTime;
    noEcc.endForce = 20.0;
    noEcc.samples = {SensorSample(0, 0.0), SensorSample(100, 10.0), SensorSample(200, 20.0)};
    const auto noEccRep = formulas.calculateRepParams(noEcc);
    assert(noEccRep.availabilityAt(13) == insufficient);
    assert(noEccRep.availabilityAt(35) == insufficient);
    SeriesData noEccSet = series;
    noEccSet.reps = {noEcc, second};
    const auto noEccResult = formulas.calculateAllParams(noEccSet);
    assert(noEccResult.availabilityAt(13) == insufficient);
    assert(noEccResult.availabilityAt(35) == insufficient);
    assert(noEccResult.availabilityAt(63) == insufficient);
    assert(noEccResult.availabilityAt(50) == insufficient);

    RepetitionData noConc = first;
    noConc.peakTime = noConc.startTime;
    noConc.startForce = 20.0;
    noConc.samples = {SensorSample(0, 20.0), SensorSample(100, 10.0), SensorSample(200, 0.0)};
    assert(formulas.calculateRepParams(noConc).availabilityAt(25) == insufficient);
    SeriesData noConcSet = series;
    noConcSet.reps = {noConc, second};
    const auto noConcResult = formulas.calculateAllParams(noConcSet);
    for (std::size_t index : {25u, 26u, 27u, 51u, 54u, 61u})
        assert(noConcResult.availabilityAt(index) == insufficient);

    RepetitionData zero = first;
    zero.peakForce = 0.0;
    zero.samples = {SensorSample(0, 0.0), SensorSample(100, 0.0), SensorSample(200, 0.0)};
    const auto zeroRep = formulas.calculateRepParams(zero);
    assert(zeroRep.availabilityAt(8) == available && near(zeroRep.I_impulse, 0.0));
    SeriesData zeroSet = series;
    zeroSet.reps = {zero};
    const auto zeroResult = formulas.calculateAllParams(zeroSet);
    assert(zeroResult.availabilityAt(31) == insufficient);
    assert(zeroResult.availabilityAt(63) == insufficient);

    RepetitionData gaps = first;
    // Keep redundant metadata consistent while testing missing intervals.
    gaps.startForce = gaps.endForce = 1.0;
    gaps.peakForce = 2.0;
    gaps.samples = {SensorSample(0, 1.0), SensorSample(), SensorSample(100, 2.0),
                    SensorSample(), SensorSample(200, 1.0)};
    assert(formulas.calculateRepParams(gaps).availabilityAt(8) == insufficient);
    SeriesData gapsSet = series;
    gapsSet.reps = {gaps, second};
    const auto gapsResult = formulas.calculateAllParams(gapsSet);
    assert(gapsResult.availabilityAt(8) == insufficient);
    assert(gapsResult.availabilityAt(9) == insufficient);

    // BF-048/051: use the explicit 500 ms offline analysis bound,
    // not the live detector's 100 ms default or a clinical threshold.
    const std::vector<SensorSample> interrupted{
        SensorSample(0, 10.0), SensorSample(100, 10.0),
        SensorSample(10000, 10.0), SensorSample(10100, 10.0)};
    assert(near(formulas.calculateImpulse(interrupted), 2.0));
    assert(near(Formulas::calculateForceIntervalCoverage(interrupted), 200.0 / 10100.0));
    assert(near(Formulas::calculateForceIntervalCoverage(wrapped), 1.0));
    assert(near(formulas.calculateTotalTUT({interrupted}, 0.5), 0.2));
    assert(near(formulas.calculateAvgTUT({interrupted}, 0.5), 0.2));
    auto nanTrace = interrupted;
    nanTrace[1].force = std::numeric_limits<double>::quiet_NaN();
    assert(near(formulas.calculateTotalTUT({nanTrace}, 0.5), 0.1));
    assert(near(formulas.calculateAvgTUT({nanTrace}, 0.5), 0.1));
    for (double invalidThreshold : {-0.1, 1.1, std::numeric_limits<double>::quiet_NaN(),
                                    std::numeric_limits<double>::infinity()}) {
        assert(near(formulas.calculateAvgTUT({interrupted}, invalidThreshold), 0.0));
        assert(near(formulas.calculateTotalTUT({interrupted}, invalidThreshold), 0.0));
    }
    const std::vector<SensorSample> noInterval{
        SensorSample(0, 10.0), SensorSample(1000, 10.0)};
    assert(near(formulas.calculateAvgTUT({interrupted, noInterval}, 0.5), 0.2));
    RepetitionData interruptedRep = first;
    interruptedRep.samples = interrupted;
    interruptedRep.startTime = 0;
    interruptedRep.peakTime = 100;
    interruptedRep.endTime = 10100;
    interruptedRep.startForce = interruptedRep.peakForce = interruptedRep.endForce = 10.0;
    auto partialResult = formulas.calculateRepParams(interruptedRep);
    assert(partialResult.availabilityAt(8) == ParameterAvailability::InsufficientData);
    assert(near(partialResult.I_impulse, 2.0));
    SeriesData interruptedSet = series;
    interruptedSet.startTime = 0;
    interruptedSet.endTime = 10100;
    interruptedSet.reps = {interruptedRep};
    auto partialSetResult = formulas.calculateAllParams(interruptedSet);
    assert(partialSetResult.availabilityAt(8) == ParameterAvailability::InsufficientData);
    assert(partialSetResult.availabilityAt(48) == ParameterAvailability::InsufficientData);
    assert(partialSetResult.availabilityAt(49) == ParameterAvailability::InsufficientData);

    series.reps = {first, second};
    const BiomechanicalParams result = formulas.calculateAllParams(series);

    assert(result.availabilityAt(0) == ParameterAvailability::Available);
    assert(result.availabilityAt(4) == ParameterAvailability::Available);
    assert(result.availabilityAt(2) == ParameterAvailability::Available);
    assert(result.availabilityAt(3) == ParameterAvailability::Available);
    assert(result.availabilityAt(18) == ParameterAvailability::Available);
    assert(result.availabilityAt(14) == ParameterAvailability::Available);
    assert(near(result.T_rest_rep, 0.05));
    assert(result.availabilityAt(20) == ParameterAvailability::Available);
    assert(result.availabilityAt(29) == ParameterAvailability::RequiresAdditionalSensor);
    assert(result.availabilityAt(39) == ParameterAvailability::RequiresAdditionalSensor);
    assert(result.availabilityAt(52) == ParameterAvailability::RequiresAdditionalSensor);
    assert(result.availabilityAt(53) == ParameterAvailability::RequiresHistory);
    assert(result.availabilityAt(58) == ParameterAvailability::RequiresCalibration);
    assert(result.availabilityAt(64) == ParameterAvailability::RequiresHistory);
    assert(result.availabilityAt(24) == ParameterAvailability::Available);
    assert(result.availabilityAt(45) == ParameterAvailability::Available);
    assert(std::string(BiomechanicalParams::parameterUnit(45)) == "m/s");
    assert(result.availabilityAt(62) == ParameterAvailability::RequiresHistory);

    Formulas uncalibrated;
    assert(near(uncalibrated.getElasticConstant(), 0.0));
    assert(near(uncalibrated.getPatientMass(), 0.0));
    const BiomechanicalParams withoutCalibration = uncalibrated.calculateAllParams(series);
    assert(withoutCalibration.availabilityAt(20) == ParameterAvailability::RequiresCalibration);
    assert(withoutCalibration.availabilityAt(24) == ParameterAvailability::RequiresCalibration);
    assert(withoutCalibration.availabilityAt(45) == ParameterAvailability::RequiresCalibration);

    SeriesData undersampled = series;
    undersampled.reps[0].samples.clear();
    const BiomechanicalParams rejected = formulas.calculateAllParams(undersampled);
    assert(rejected.availabilityAt(0) == ParameterAvailability::InvalidInput);

    SeriesData outOfOrder = series;
    outOfOrder.reps[0].samples = {
        SensorSample(0, 0.0),
        SensorSample(200, 20.0),
        SensorSample(100, 0.0)
    };
    const BiomechanicalParams invalidClock = formulas.calculateAllParams(outOfOrder);
    assert(invalidClock.availabilityAt(0) == ParameterAvailability::InvalidInput);

    // A missing historical or sensor-dependent metric is never advertised as
    // a measured result merely because its reset numeric field happens to be 0.
    assert(result.availabilityAt(53) != ParameterAvailability::Available);
    assert(result.availabilityAt(58) != ParameterAvailability::Available);
    assert(result.availabilityAt(64) != ParameterAvailability::Available);


    // Session metrics use distinct sets, not a single set's proxy values.
    SeriesData set1 = series;
    set1.seriesNumber = 1;
    SeriesData set2 = series;
    set2.seriesNumber = 2;
    SeriesData set3 = series;
    set3.seriesNumber = 3;
    const auto shiftAndScale = [](SeriesData& set, std::uint32_t offset, double scale) {
        set.startTime += offset;
        set.endTime += offset;
        for (auto& rep : set.reps) {
            rep.startTime += offset;
            rep.peakTime += offset;
            rep.endTime += offset;
            rep.startForce *= scale;
            rep.peakForce *= scale;
            rep.endForce *= scale;
            for (auto& sample : rep.samples) {
                sample.timestamp += offset;
                sample.force *= scale;
            }
        }
    };
    shiftAndScale(set2, 1000u, 1.1);
    shiftAndScale(set3, 2000u, 0.75);
    const BiomechanicalParams sessionResult =
        formulas.calculateSessionParams({set3, set1, set2});
    assert(sessionResult.availabilityAt(16) == ParameterAvailability::Available);
    assert(near(sessionResult.T_rest_set, 0.55));
    assert(sessionResult.availabilityAt(33) == ParameterAvailability::Available);
    assert(sessionResult.FI_inter > 0.0);
    assert(sessionResult.availabilityAt(46) == ParameterAvailability::Available);
    assert(sessionResult.FMC > 0.0);
    assert(sessionResult.availabilityAt(47) == ParameterAvailability::Available);
    assert(std::isfinite(sessionResult.ISI));
    assert(sessionResult.availabilityAt(40) == ParameterAvailability::Available);
    assert(sessionResult.F_grand_mean > 0.0);
    assert(sessionResult.availabilityAt(41) == ParameterAvailability::Available);
    assert(sessionResult.I_total > 0.0);
    assert(sessionResult.availabilityAt(42) == ParameterAvailability::Available);
    assert(sessionResult.V_training > 0.0);
    assert(sessionResult.availabilityAt(44) == ParameterAvailability::Available);
    assert(near(sessionResult.D_training, 6.0 / 2.45));
    assert(sessionResult.availabilityAt(55) == ParameterAvailability::Available);
    assert(sessionResult.availabilityAt(57) == ParameterAvailability::Available);
    assert(sessionResult.availabilityAt(60) == ParameterAvailability::Available);

    // BF-060: TAI compares the first and third series, even with more sets.
    auto set4 = set1;
    set4.seriesNumber = 4;
    shiftAndScale(set4, 3000u, 0.5);
    const auto fourSetSession = formulas.calculateSessionParams({set4, set2, set1, set3});
    assert(fourSetSession.availabilityAt(55) == ParameterAvailability::Available);
    assert(near(fourSetSession.TAI, sessionResult.TAI));
    assert(!near(fourSetSession.FI_inter, sessionResult.FI_inter));
    auto strongerFourth = set1;
    strongerFourth.seriesNumber = 4;
    shiftAndScale(strongerFourth, 3000u, 1.5);
    const auto strongerSession = formulas.calculateSessionParams({set1, set2, set3, strongerFourth});
    assert(strongerSession.availabilityAt(55) == ParameterAvailability::Available);
    assert(near(strongerSession.TAI, sessionResult.TAI));

    // BF-059: no density/rest metric from ambiguous or overlapping intervals.
    auto invalidSet = set1;
    invalidSet.reps[0].startTime = invalidSet.startTime - 1u;
    assert(formulas.calculateAllParams(invalidSet).availabilityAt(0) == ParameterAvailability::InvalidInput);
    invalidSet = set1;
    invalidSet.reps[1].endTime = invalidSet.endTime + 1u;
    assert(formulas.calculateAllParams(invalidSet).availabilityAt(0) == ParameterAvailability::InvalidInput);
    invalidSet = set1;
    invalidSet.reps[1].startTime = invalidSet.reps[0].endTime - 1u;
    assert(formulas.calculateAllParams(invalidSet).availabilityAt(0) == ParameterAvailability::InvalidInput);
    invalidSet = set2;
    shiftAndScale(invalidSet, static_cast<std::uint32_t>(-800), 1.0);
    assert(formulas.calculateSessionParams({set1, invalidSet}).availabilityAt(44) ==
           ParameterAvailability::InvalidInput);
    invalidSet = set2;
    invalidSet.seriesNumber = set1.seriesNumber;
    assert(formulas.calculateSessionParams({set1, invalidSet}).availabilityAt(44) ==
           ParameterAvailability::InvalidInput);
    // Exact boundary contact and rollover remain legitimate.
    auto touchingSet = set2;
    shiftAndScale(touchingSet, set1.endTime - touchingSet.startTime, 1.0);
    auto touchingResult = formulas.calculateSessionParams({set1, touchingSet});
    assert(touchingResult.availabilityAt(44) == ParameterAvailability::Available);
    assert(touchingResult.availabilityAt(16) == ParameterAvailability::Available);
    assert(near(touchingResult.T_rest_set, 0.0));
    auto wrapSet1 = set1;
    auto wrapSet2 = set2;
    shiftAndScale(wrapSet1, 0xffffff00u, 1.0);
    shiftAndScale(wrapSet2, 0xffffff00u, 1.0);
    assert(formulas.calculateSessionParams({wrapSet2, wrapSet1}).availabilityAt(44) ==
           ParameterAvailability::Available);

    const BiomechanicalParams oneSetSession = formulas.calculateSessionParams({set1});
    assert(oneSetSession.availabilityAt(33) == ParameterAvailability::InsufficientData);
    assert(oneSetSession.availabilityAt(46) == ParameterAvailability::InsufficientData);
    assert(oneSetSession.availabilityAt(47) == ParameterAvailability::InsufficientData);
    assert(oneSetSession.availabilityAt(60) == ParameterAvailability::InsufficientData);
    const BiomechanicalParams uncalibratedSession =
        uncalibrated.calculateSessionParams({set1, set2, set3});
    assert(uncalibratedSession.availabilityAt(57) ==
           ParameterAvailability::RequiresCalibration);
    assert(uncalibratedSession.availabilityAt(55) ==
           ParameterAvailability::RequiresCalibration);

    std::cout << "Biomechanical parameter availability and timestamp integration passed\n";
    return 0;
}
