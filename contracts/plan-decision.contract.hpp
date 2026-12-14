#pragma once
#include "adoption-decisions/domain/decision-rules.hpp"
#include "augur/contract_runtime.hpp"
#include "contracts/contract-support.hpp"

/** C-7: adoption needs a playable artifact of the chosen commit; every decision keeps a reason. */
namespace contracts {
inline const auto plan_decision_checks = augur::post_only(
    [](const conflux::Result<conflux::adoption_decisions::AdoptionDecision>& result,
       const conflux::adoption_decisions::DecisionContext& ctx, const conflux::adoption_decisions::DecisionDraft& draft,
       const conflux::adoption_decisions::DecisionStamp&) -> augur::Verdict {
      using conflux::adoption_decisions::Verdict;
      if (!result.ok()) return augur::pass();
      if (result.value().reason.empty()) return augur::fail("decision without reason");
      if (draft.verdict != Verdict::Adopted) return augur::pass();
      const auto& e = ctx.evidence;
      return support::holds(e.has_value() && std::optional<std::string>(e->commit) == draft.commit && !e->artifactIds.empty(),
                            "adopted without playable artifact");
    });
}  // namespace contracts
