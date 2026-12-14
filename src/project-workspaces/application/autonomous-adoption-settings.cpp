#include "project-workspaces/application/autonomous-adoption-settings.hpp"

namespace conflux::project_workspaces {

Result<AutonomousAdoptionPolicy> configureAutonomousAdoption(const WorkspaceDeps& deps, const std::string& projectCode, const Json& input) {
  auto policy = parseAutonomousAdoptionPolicy(input);
  if (!policy) return policy;
  return deps.workspacesSerial->run(projectCode, [&]() -> Result<AutonomousAdoptionPolicy> {
    auto workspace = requireWorkspace(deps.workspaces, projectCode);
    if (!workspace) return workspace.failure();
    ProjectWorkspace updated = workspace.value();
    updated.autonomousAdoption = policy.value();
    updated.updatedAt = deps.clock->now();
    deps.workspaces->put(updated);
    return policy.value();
  });
}

}  // namespace conflux::project_workspaces
