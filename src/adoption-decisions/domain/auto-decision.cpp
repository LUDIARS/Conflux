#include "adoption-decisions/domain/auto-decision.hpp"

#include <algorithm>

#include "adoption-decisions/domain/decision-rules.hpp"
#include "shared/text.hpp"
#include "augur/contract_runtime.hpp" /* augur-inject:import:c8051dbf */
#include "../../../contracts/plan-auto-decision.contract.hpp" /* augur-inject:contract-predicate:7f89ed9d */

namespace conflux::adoption_decisions {

Result<AdoptionDecision> planAutoDecision(const evolution_streams::Variant& variant, const AdoptionEvidence& evidence,
                                          const Assessment& assessment, const std::string& fingerprint,
                                          const evolution_streams::Stamp& stamp) { return ::augur::invoke_observed(::augur::ContractSpec{"C-24", "c4b717cb", "src/adoption-decisions/domain/auto-decision.cpp:10"}, contracts::plan_auto_decision_checks, [&]() -> Result<AdoptionDecision> { /* augur-inject:contract-wrap:c4b717cb */
  const auto& status = evidence.status;
  const auto& build = status.targetBuild;
  const auto& commit = status.targetCommit;
  DecisionContext ctx{DecisionVariant{variant.id, variant.projectCode, variant.tideId}, std::nullopt};
  if (build && status.target == playable_results::TargetResultState::Playable) {
    PlayableEvidence playable{build->commit, build->id, {}};
    for (const auto& artifact : status.targetArtifacts) playable.artifactIds.push_back(artifact.id);
    std::stable_sort(playable.artifactIds.begin(), playable.artifactIds.end(),
                     [](const std::string& a, const std::string& b) { return utf16Less(a, b); });
    ctx.evidence = std::move(playable);
  }
  DecisionDraft draft;
  draft.projectCode = variant.projectCode;
  draft.variantId = variant.id;
  switch (assessment.verdict) {
    case AutomaticVerdict::Adopt: draft.verdict = Verdict::Adopted; break;
    case AutomaticVerdict::Hold: draft.verdict = Verdict::Held; break;
    case AutomaticVerdict::Reject: draft.verdict = Verdict::Declined; break;
  }
  if (commit && !commit->empty()) draft.commit = commit;
  draft.reason = assessment.rationale;
  draft.decidedBy = AUTOMATIC_ACTOR;
  auto planned = planDecision(ctx, draft, DecisionStamp{stamp.id, stamp.at});
  if (!planned) return planned.failure();
  AdoptionDecision decision = planned.value();
  decision.origin = DecisionOrigin::System;
  decision.automation = AutomaticDecisionTrace{assessment.verdict, fingerprint, evidence.playtestIds, evidence.ratingIds};
  return decision;
}, variant, evidence, assessment, fingerprint, stamp); /* augur-inject:contract-end:c4b717cb */ }

}  // namespace conflux::adoption_decisions
