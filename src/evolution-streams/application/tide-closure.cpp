#include "evolution-streams/application/tide-closure.hpp"

#include "cc-management-feed/application/signal-use-cases.hpp"
#include "cc-management-feed/domain/outcome-signals.hpp"
#include "project-workspaces/application/workspace-use-cases.hpp"

namespace conflux::evolution_streams {

using project_workspaces::requireWorkspace;

Result<TideClosurePlan> closeTide(const TideClosureDeps& deps, const std::string& projectCode, const std::string& slug,
                                  const TideClosureDraft& draft) {
  return deps.workspacesSerial->run(projectCode, [&]() -> Result<TideClosurePlan> {
    auto workspace = requireWorkspace(deps.workspaces, projectCode);
    if (!workspace) return workspace.failure();
    std::optional<Tide> tide;
    for (auto& entry : deps.tides->listByProject(projectCode)) {
      if (entry.slug == slug) {
        tide = std::move(entry);
        break;
      }
    }
    if (!tide) return fail("tide_not_found", "潮流 " + slug + " はこのプロジェクトにありません");
    auto planned = planTideClosure(*tide, draft, deps.clock->now());
    if (!planned) return planned;
    if (const auto* closed = std::get_if<TideClosed>(&planned.value())) deps.tides->put(closed->tide);
    cc_management_feed::queueStoredSignal(deps, cc_management_feed::tideClosedSignal(closedTideOf(planned.value())));
    return planned;
  });
}

}  // namespace conflux::evolution_streams
