#include "adoption-decisions/application/autonomous-adoption-status.hpp"

#include "evolution-streams/application/proposal-intake.hpp"
#include "project-workspaces/application/workspace-use-cases.hpp"

namespace conflux::adoption_decisions {

using project_workspaces::requireWorkspace;

Result<AutonomousAdoptionStatus> readAutonomousAdoptionStatus(const AdoptionStatusDeps& deps, const std::string& projectCode) {
  return deps.workspacesSerial->run(projectCode, [&]() -> Result<AutonomousAdoptionStatus> {
    auto workspace = requireWorkspace(deps.workspaces, projectCode);
    if (!workspace) return workspace.failure();
    const auto tides = deps.tides->listByProject(projectCode);
    const auto variants = deps.variants->listByProject(projectCode);
    const auto decisions = deps.decisions->listByProject(projectCode);
    AutonomousAdoptionStatus status;
    status.policy = workspace.value().autonomousAdoption.value_or(project_workspaces::DEFAULT_AUTONOMOUS_ADOPTION);
    status.activeCount = evolution_streams::countActiveVariants(variants, decisions, tides);
    for (const auto& variant : variants) {
      if (variant.proposal) status.proposals.push_back(ProposalEntry{variant.proposal->id, variant.tideId, variant.id});
    }
    status.decisions = decisions;
    return status;
  });
}

void to_json(Json& j, const ProposalEntry& v) {
  j = Json::object();
  j["proposalId"] = v.proposalId;
  j["tideId"] = v.tideId;
  j["variantId"] = v.variantId;
}

void to_json(Json& j, const AutonomousAdoptionStatus& v) {
  j = Json::object();
  j["policy"] = v.policy;
  j["activeCount"] = v.activeCount;
  j["proposals"] = v.proposals;
  j["decisions"] = v.decisions;
}

}  // namespace conflux::adoption_decisions
