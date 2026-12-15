#include "rehabilitation/ProgressionRules.hpp"

#include <cstdio>
#include <cstdlib>
#include <limits>

// Always active, including Release/NDEBUG builds.
#define REQUIRE(condition) do { \
    if (!(condition)) { \
        std::fprintf(stderr, "Progression regression failed at line %d: %s\n", __LINE__, #condition); \
        std::abort(); \
    } \
} while (false)
using namespace biofeedback::rehabilitation;

int main() {
    ProgressionPolicy policy;
    policy.maximumPermittedPain = 3;
    policy.minimumCompletedDoseRatio = 0.8;
    policy.minimumQualifyingSessions = 2;

    SessionEvidence good;
    good.painBefore = 2;
    good.painAfter = 2;
    good.painAt24Hours = 1;
    good.completedDoseRatio = 1.0;
    good.movementQualityAcceptable = true;

    // BF-RPI-C11: test the existing approval gate, not clinical efficacy.
    for (const auto decision : {ProgressionDecision::NotEvaluable, ProgressionDecision::Hold,
                               ProgressionDecision::Review, ProgressionDecision::SuggestProgress,
                               ProgressionDecision::RegressionReview}) {
        const ProgressionAssessment assessment{decision, "synthetic", true};
        for (bool authenticated : {false, true})
            for (bool approved : {false, true})
                REQUIRE(ProgressionRules::clinicianMayApprove(assessment, authenticated, approved)
                    == (decision == ProgressionDecision::SuggestProgress && authenticated && approved));
    }
    for (int flag = 0; flag < 3; ++flag) {
        auto unsafe = good;
        unsafe.redFlag = flag == 0;
        unsafe.adverseEvent = flag == 1;
        unsafe.postOperativeRestrictionConflict = flag == 2;
        const auto assessment = ProgressionRules::evaluate(unsafe, 5, policy);
        REQUIRE(assessment.decision == ProgressionDecision::Review);
        REQUIRE(assessment.requiresClinicianApproval);
        REQUIRE(!ProgressionRules::clinicianMayApprove(assessment, true, true));
    }

    auto first = ProgressionRules::evaluate(good, 0, policy);
    REQUIRE(first.decision == ProgressionDecision::Hold);
    REQUIRE(!ProgressionRules::clinicianMayApprove(first, true, true));

    auto ready = ProgressionRules::evaluate(good, 1, policy);
    REQUIRE(ready.decision == ProgressionDecision::SuggestProgress);
    REQUIRE(!ProgressionRules::clinicianMayApprove(ready, false, true));
    REQUIRE(!ProgressionRules::clinicianMayApprove(ready, true, false));
    REQUIRE(ProgressionRules::clinicianMayApprove(ready, true, true));

    auto missing = good;
    missing.painAt24Hours = -1;
    REQUIRE(ProgressionRules::evaluate(missing, 5, policy).decision ==
           ProgressionDecision::NotEvaluable);

    auto painWorse = good;
    painWorse.painAt24Hours = 5;
    REQUIRE(ProgressionRules::evaluate(painWorse, 5, policy).decision ==
           ProgressionDecision::RegressionReview);

    auto lowDose = good;
    lowDose.completedDoseRatio = 0.5;
    REQUIRE(ProgressionRules::evaluate(lowDose, 5, policy).decision ==
           ProgressionDecision::Hold);

    auto poorQuality = good;
    poorQuality.movementQualityAcceptable = false;
    REQUIRE(ProgressionRules::evaluate(poorQuality, 5, policy).decision ==
           ProgressionDecision::Hold);

    auto redFlag = good;
    redFlag.redFlag = true;
    REQUIRE(ProgressionRules::evaluate(redFlag, 5, policy).decision ==
           ProgressionDecision::Review);

    auto restriction = good;
    restriction.postOperativeRestrictionConflict = true;
    REQUIRE(ProgressionRules::evaluate(restriction, 5, policy).decision ==
           ProgressionDecision::Review);

    auto calibratedPolicy = policy;
    calibratedPolicy.requireCalibratedMeasurement = true;
    REQUIRE(ProgressionRules::evaluate(good, 5, calibratedPolicy).decision ==
           ProgressionDecision::NotEvaluable);
    good.calibratedMeasurementValid = true;
    REQUIRE(ProgressionRules::evaluate(good, 5, calibratedPolicy).decision ==
           ProgressionDecision::SuggestProgress);

    auto invalidPolicy = policy;
    invalidPolicy.minimumCompletedDoseRatio = 2.0;
    REQUIRE(ProgressionRules::evaluate(good, 5, invalidPolicy).decision ==
           ProgressionDecision::NotEvaluable);
    invalidPolicy.minimumCompletedDoseRatio = std::numeric_limits<double>::quiet_NaN();
    REQUIRE(ProgressionRules::evaluate(good, 5, invalidPolicy).decision ==
           ProgressionDecision::NotEvaluable);

    // BF-152: explicit review flags remain visible despite invalid configuration/history.
    const auto flagWithBadPolicy = ProgressionRules::evaluate(redFlag, -1, invalidPolicy);
    REQUIRE(flagWithBadPolicy.decision == ProgressionDecision::Review);
    REQUIRE(flagWithBadPolicy.reason == "RED_FLAG_REQUIRES_CLINICAL_REVIEW");
    REQUIRE(!ProgressionRules::clinicianMayApprove(flagWithBadPolicy, true, true));
    auto adverse = good;
    adverse.adverseEvent = true;
    REQUIRE(ProgressionRules::evaluate(adverse, -1, invalidPolicy).reason ==
            "ADVERSE_EVENT_REQUIRES_REVIEW");
    REQUIRE(ProgressionRules::evaluate(restriction, -1, invalidPolicy).reason ==
            "POST_OPERATIVE_RESTRICTION_CONFLICT");

    // BF-153: poor movement quality must not mask adverse symptom response.
    painWorse.movementQualityAcceptable = false;
    REQUIRE(ProgressionRules::evaluate(painWorse, 5, policy).decision ==
            ProgressionDecision::RegressionReview);
    // BF-154: high baseline pain blocks a suggestion under the configured policy.
    auto highBaseline = good;
    highBaseline.painBefore = policy.maximumPermittedPain + 1;
    const auto baselineAssessment = ProgressionRules::evaluate(highBaseline, 5, policy);
    REQUIRE(baselineAssessment.decision == ProgressionDecision::Review);
    REQUIRE(baselineAssessment.reason == "BASELINE_PAIN_EXCEEDS_CONFIGURED_POLICY");
    REQUIRE(!ProgressionRules::clinicianMayApprove(baselineAssessment, true, true));
    highBaseline.painBefore = policy.maximumPermittedPain;
    REQUIRE(ProgressionRules::evaluate(highBaseline, 5, policy).decision ==
            ProgressionDecision::SuggestProgress);
    // BF-155: the maximum representable count is valid and must not overflow.
    auto largePolicy = policy;
    largePolicy.minimumQualifyingSessions = std::numeric_limits<int>::max();
    REQUIRE(ProgressionRules::evaluate(good, std::numeric_limits<int>::max(), largePolicy).decision ==
            ProgressionDecision::SuggestProgress);
    REQUIRE(ProgressionRules::evaluate(good, std::numeric_limits<int>::max() - 1, largePolicy).decision ==
            ProgressionDecision::SuggestProgress);
    REQUIRE(ProgressionRules::evaluate(good, std::numeric_limits<int>::max() - 2, largePolicy).decision ==
            ProgressionDecision::Hold);
    auto invalidEvidence = good;
    invalidEvidence.completedDoseRatio = std::numeric_limits<double>::quiet_NaN();
    REQUIRE(ProgressionRules::evaluate(invalidEvidence, 5, policy).decision ==
           ProgressionDecision::NotEvaluable);
    invalidEvidence = good;
    invalidEvidence.painAfter = -2;
    REQUIRE(ProgressionRules::evaluate(invalidEvidence, 5, policy).decision ==
           ProgressionDecision::NotEvaluable);
    // Configuration boundaries are software contracts, not treatment recommendations.
    auto boundary = good;
    boundary.painBefore = boundary.painAfter = boundary.painAt24Hours = 0;
    boundary.completedDoseRatio = 0.0;
    ProgressionPolicy limits;
    limits.maximumPermittedPain = 0;
    limits.minimumCompletedDoseRatio = 0.0;
    limits.minimumQualifyingSessions = 1;
    REQUIRE(ProgressionRules::evaluate(boundary, 0, limits).decision ==
            ProgressionDecision::SuggestProgress);
    limits.minimumCompletedDoseRatio = 1.0;
    REQUIRE(ProgressionRules::evaluate(boundary, 0, limits).reason ==
            "PRESCRIBED_DOSE_NOT_TOLERATED");
    boundary.completedDoseRatio = 1.0;
    REQUIRE(ProgressionRules::evaluate(boundary, 0, limits).decision ==
            ProgressionDecision::SuggestProgress);
    REQUIRE(ProgressionRules::evaluate(boundary, -1, limits).reason ==
            "INVALID_POLICY_OR_HISTORY");
    limits.maximumPermittedPain = 11;
    REQUIRE(ProgressionRules::evaluate(boundary, 0, limits).reason ==
            "INVALID_POLICY_OR_HISTORY");
    limits.maximumPermittedPain = 0;
    limits.minimumCompletedDoseRatio = std::numeric_limits<double>::infinity();
    REQUIRE(ProgressionRules::evaluate(boundary, 0, limits).reason ==
            "INVALID_POLICY_OR_HISTORY");
    // Every combination of explicit review flags takes precedence over
    // incomplete evidence and invalid policy/history.
    for (unsigned mask = 1; mask < 8; ++mask) {
        SessionEvidence incomplete;
        incomplete.redFlag = (mask & 1u) != 0;
        incomplete.adverseEvent = (mask & 2u) != 0;
        incomplete.postOperativeRestrictionConflict = (mask & 4u) != 0;
        const auto result = ProgressionRules::evaluate(incomplete, -1, limits);
        REQUIRE(result.decision == ProgressionDecision::Review);
        REQUIRE(result.requiresClinicianApproval);
        REQUIRE(!ProgressionRules::clinicianMayApprove(result, true, true));
        REQUIRE(result.reason == (incomplete.redFlag ? "RED_FLAG_REQUIRES_CLINICAL_REVIEW" :
            incomplete.adverseEvent ? "ADVERSE_EVENT_REQUIRES_REVIEW" :
            "POST_OPERATIVE_RESTRICTION_CONFLICT"));
    }
    return 0;
}
