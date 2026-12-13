#include "project-workspaces/application/workspace-use-cases.hpp"

#include "project-workspaces/domain/flow-observation.hpp"

namespace conflux::project_workspaces {

Result<ProjectWorkspace> configureWorkspace(const WorkspaceDeps& deps, const WorkspaceSettingsInput& input) {
  return deps.workspacesSerial->run(input.projectCode, [&]() -> Result<ProjectWorkspace> {
    const auto existing = deps.workspaces->get(input.projectCode);
    auto planned = planWorkspace(existing, input, deps.clock->now());
    if (!planned) return planned;
    deps.workspaces->put(planned.value());
    return planned;
  });
}

Result<ProjectWorkspace> requireWorkspace(const std::shared_ptr<RecordStore<ProjectWorkspace>>& workspaces, const std::string& projectCode) {
  auto ws = workspaces->get(projectCode);
  if (ws) return *std::move(ws);
  return fail("project_not_found", "プロジェクト " + projectCode + " は Cf に登録されていません");
}

Result<ProjectWorkspace> refreshFlowObservation(const FlowObservationDeps& deps, const std::string& projectCode) {
  return deps.workspacesSerial->run(projectCode, [&]() -> Result<ProjectWorkspace> {
    auto ws = requireWorkspace(deps.workspaces, projectCode);
    if (!ws) return ws;
    const auto lookup = deps.registry->lookup(ws.value().ccProjectCode);
    const auto now = deps.clock->now();
    ProjectWorkspace updated = ws.value();
    updated.flowObservation = observeFlowFlag(lookup, now);
    updated.updatedAt = now;
    deps.workspaces->put(updated);
    return updated;
  });
}

}  // namespace conflux::project_workspaces
