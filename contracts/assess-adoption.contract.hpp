#pragma once
#include "adoption-decisions/domain/auto-adoption-rules.hpp"
#include "augur/contract_runtime.hpp"
#include "contracts/contract-support.hpp"

/** C-23: adopt only under an enabled policy, a playable target build and the required evidence. */
namespace contracts {
inline const auto assess_adoption_checks = augur::post_only(
    [](const conflux::adoption_decisions::Assessment& result, const conflux::project_workspaces::AutonomousAdoptionPolicy& policy,
       const conflux::adoption_decisions::TrialMetrics& evidence) -> augur::Verdict {
      using conflux::adoption_decisions::AutomaticVerdict;
      using conflux::playable_results::TargetResultState;
      if (!policy.enabled || evidence.target != TargetResultState::Playable) {
        return support::holds(result.verdict == AutomaticVerdict::Hold, "unsafe build or disabled policy");
      }
      if (result.verdict != AutomaticVerdict::Adopt) return augur::pass();
      return support::holds(evidence.measuredTrials >= policy.minPlaytests && evidence.ratingCount >= policy.minRatings &&
                                evidence.ratingScore.has_value() && *evidence.ratingScore >= policy.minRatingScore &&
                                evidence.criticalBugs <= policy.maxCriticalBugs && evidence.failureRate <= policy.maxFailureRate,
                            "adopted without the required evidence");
    });
}  // namespace contracts
