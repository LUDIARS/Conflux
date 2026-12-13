#include "adoption-decisions/domain/auto-decision.hpp"

#include <algorithm>

#include "adoption-decisions/domain/decision-rules.hpp"
#include "shared/text.hpp"

namespace conflux::adoption_decisions {

Result<AdoptionDecision> planAutoDecision(const evolution_streams::Variant& variant, const AdoptionEvidence& evidence,
                                          const Assessment& assessment, const std::string& fingerprint,
                                          const evolution_streams::Stamp& stamp) {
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
}

}  // namespace conflux::adoption_decisions
