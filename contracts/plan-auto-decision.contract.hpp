#pragma once
#include <string>

#include "adoption-decisions/domain/auto-decision.hpp"
#include "augur/contract_runtime.hpp"
#include "contracts/contract-support.hpp"

/** C-24: an automatic decision keeps its target version, actor, evidence ids and reason. */
namespace contracts {
inline const auto plan_auto_decision_checks = augur::post_only(
    [](const conflux::Result<conflux::adoption_decisions::AdoptionDecision>& result, const conflux::evolution_streams::Variant& variant,
       const conflux::adoption_decisions::AdoptionEvidence& evidence, const conflux::adoption_decisions::Assessment& assessment,
       const std::string& fingerprint, const conflux::evolution_streams::Stamp&) -> augur::Verdict {
      using conflux::adoption_decisions::AutomaticVerdict;
      using conflux::adoption_decisions::DecisionOrigin;
      using conflux::playable_results::TargetResultState;
      if (!result.ok()) {
        // The TypeScript predicate returns a bare boolean here; false reads as "predicate failed".
        return support::holds(assessment.verdict == AutomaticVerdict::Adopt && evidence.status.target != TargetResultState::Playable,
                              "predicate failed");
      }
      const auto& decision = result.value();
      const auto& trace = decision.automation;
      return support::holds(decision.variantId == variant.id && decision.target.commit == evidence.status.targetCommit &&
                                decision.origin == DecisionOrigin::System && !decision.decidedBy.empty() &&
                                decision.reason == assessment.rationale && trace && trace->fingerprint == fingerprint &&
                                support::join(trace->ratingIds) == support::join(evidence.ratingIds) &&
                                support::join(trace->playtestIds) == support::join(evidence.playtestIds),
                            "automatic decision lost its provenance");
    });
}  // namespace contracts
