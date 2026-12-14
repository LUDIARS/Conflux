#include "adoption-decisions/application/decision-use-cases.hpp"

#include <algorithm>
#include <optional>
#include <vector>

#include "cc-management-feed/application/signal-use-cases.hpp"
#include "cc-management-feed/domain/outcome-signals.hpp"
#include "evolution-streams/application/flow-use-cases.hpp"
#include "project-workspaces/application/workspace-use-cases.hpp"

namespace conflux::adoption_decisions {

using evolution_streams::requireVariant;
using project_workspaces::requireWorkspace;

namespace {

/** Latest succeeded build of the commit that produced artifacts. */
std::optional<PlayableEvidence> evidenceFor(const DecisionDeps& deps, const std::string& projectCode, const std::string& variantId,
                                            const std::optional<std::string>& commit) {
  if (!commit || commit->empty()) return std::nullopt;
  const auto builds = deps.builds->listByProject(projectCode);
  const auto artifacts = deps.artifacts->listByProject(projectCode);
  std::vector<playable_results::Build> candidates;
  for (const auto& b : builds) {
    if (b.variantId == variantId && b.commit == *commit && b.state == playable_results::BuildState::Succeeded) candidates.push_back(b);
  }
  std::stable_sort(candidates.begin(), candidates.end(),
                   [](const playable_results::Build& a, const playable_results::Build& b) { return a.requestedAt > b.requestedAt; });
  for (const auto& build : candidates) {
    std::vector<std::string> ids;
    for (const auto& a : artifacts) {
      if (a.buildId == build.id) ids.push_back(a.id);
    }
    if (!ids.empty()) return PlayableEvidence{*commit, build.id, ids};
  }
  return std::nullopt;
}

}  // namespace

Result<AdoptionDecision> decideAdoption(const DecisionSignalDeps& deps, const DecisionDraft& draft) {
  return deps.workspacesSerial->run(draft.projectCode, [&]() -> Result<AdoptionDecision> {
    auto ws = requireWorkspace(deps.workspaces, draft.projectCode);
    if (!ws) return ws.failure();
    auto variant = requireVariant(deps.variants, draft.projectCode, draft.variantId);
    if (!variant) return variant.failure();
    const auto evidence = evidenceFor(deps, draft.projectCode, draft.variantId, draft.commit);
    const DecisionContext ctx{DecisionVariant{variant.value().id, variant.value().projectCode, variant.value().tideId}, evidence};
    const DecisionStamp stamp{deps.ids->next("decision"), deps.clock->now()};
    auto planned = planDecision(ctx, draft, stamp);
    if (!planned) return planned;
    deps.decisions->put(planned.value());
    cc_management_feed::queueStoredSignal(deps, cc_management_feed::adoptionSignal(planned.value()));
    return planned;
  });
}

Result<AdoptionDecision> recordIntegration(const DecisionDeps& deps, const IntegrationInput& input) {
  return deps.workspacesSerial->run(input.projectCode, [&]() -> Result<AdoptionDecision> {
    const auto decision = deps.decisions->get(input.decisionId);
    if (!decision || decision->projectCode != input.projectCode) return fail("decision_not_found", "合流判断がこのプロジェクトにありません");
    auto updated = applyIntegrationReport(*decision, input, deps.clock->now());
    if (!updated) return updated;
    deps.decisions->put(updated.value());
    return updated;
  });
}

}  // namespace conflux::adoption_decisions
