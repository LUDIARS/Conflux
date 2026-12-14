#include "evolution-streams/application/proposal-intake.hpp"

#include <set>
#include <string>

#include "adoption-decisions/domain/decision-history.hpp"
#include "project-workspaces/application/workspace-use-cases.hpp"
#include "project-workspaces/domain/autonomous-adoption-policy.hpp"
#include "shared/sha256.hpp"

namespace conflux::evolution_streams {

using project_workspaces::requireWorkspace;

Result<ProposalPlan> receiveProposal(const ProposalDeps& deps, const ProposalDraft& draft) {
  return deps.workspacesSerial->run(draft.projectCode, [&]() -> Result<ProposalPlan> {
    auto workspace = requireWorkspace(deps.workspaces, draft.projectCode);
    if (!workspace) return workspace.failure();
    ProposalInput input;
    input.tides = deps.tides->listByProject(draft.projectCode);
    input.variants = deps.variants->listByProject(draft.projectCode);
    const auto decisions = deps.decisions->listByProject(draft.projectCode);
    const auto at = deps.clock->now();
    input.draft = draft;
    input.variantSlug = "p-" + sha256Hex(draft.proposalId).substr(0, 38);
    input.activeCount = countActiveVariants(input.variants, decisions, input.tides);
    input.limit = workspace.value().autonomousAdoption.value_or(project_workspaces::DEFAULT_AUTONOMOUS_ADOPTION).maxActiveVariants;
    input.tideStamp = Stamp{deps.ids->next("tide"), at};
    input.variantStamp = Stamp{deps.ids->next("variant"), at};
    auto planned = planProposal(input);
    if (!planned || std::holds_alternative<ExistingProposal>(planned.value())) return planned;
    const auto& created = std::get<CreatedProposal>(planned.value());
    if (created.createTide) deps.tides->put(created.tide);
    deps.variants->put(created.variant);
    return planned;
  });
}

std::int64_t countActiveVariants(const std::vector<Variant>& variants, const std::vector<adoption_decisions::AdoptionDecision>& decisions,
                                 const std::vector<Tide>& tides) {
  const auto effective = adoption_decisions::effectiveDecisions(decisions);
  std::set<std::string> closed;
  for (const auto& tide : tides) {
    if (tideStatus(tide) == TideStatus::Closed) closed.insert(tide.id);
  }
  std::int64_t count = 0;
  for (const auto& variant : variants) {
    if (closed.count(variant.tideId) > 0) continue;
    const auto* decision = effective.get(variant.id);
    if (!decision || decision->verdict == adoption_decisions::Verdict::Held) ++count;
  }
  return count;
}

}  // namespace conflux::evolution_streams
