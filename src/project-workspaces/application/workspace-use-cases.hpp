#pragma once
#include <memory>
#include <string>

#include "project-workspaces/domain/model.hpp"
#include "project-workspaces/domain/workspace-rules.hpp"
#include "project-workspaces/ports.hpp"
#include "shared/record-store.hpp"
#include "shared/result.hpp"
#include "shared/runtime.hpp"
#include "shared/serial-by-key.hpp"

namespace conflux::project_workspaces {

/**
 * `{ workspaces, clock }`. Like every application Deps struct it converts from any wider deps
 * (AppDeps, another Deps struct) that has the same members, as the TS structural types did.
 * `workspacesSerial` is the `serialByKey(deps.workspaces, …)` scope.
 */
struct WorkspaceDeps {
  std::shared_ptr<RecordStore<ProjectWorkspace>> workspaces;
  std::shared_ptr<Clock> clock;
  std::shared_ptr<KeyedSerializer> workspacesSerial;

  WorkspaceDeps() = default;
  template <class D>
  WorkspaceDeps(const D& d)  // NOLINT(google-explicit-constructor)
      : workspaces(d.workspaces), clock(d.clock), workspacesSerial(d.workspacesSerial) {}
};

/** `WorkspaceDeps & { registry }`. */
struct FlowObservationDeps {
  std::shared_ptr<RecordStore<ProjectWorkspace>> workspaces;
  std::shared_ptr<Clock> clock;
  std::shared_ptr<CcProjectRegistry> registry;
  std::shared_ptr<KeyedSerializer> workspacesSerial;

  FlowObservationDeps() = default;
  template <class D>
  FlowObservationDeps(const D& d)  // NOLINT(google-explicit-constructor)
      : workspaces(d.workspaces), clock(d.clock), registry(d.registry), workspacesSerial(d.workspacesSerial) {}
};

Result<ProjectWorkspace> configureWorkspace(const WorkspaceDeps& deps, const WorkspaceSettingsInput& input);

Result<ProjectWorkspace> requireWorkspace(const std::shared_ptr<RecordStore<ProjectWorkspace>>& workspaces, const std::string& projectCode);

/** Re-reads `conflux_flow` from Cc and stores the observation (never assumes enabled). */
Result<ProjectWorkspace> refreshFlowObservation(const FlowObservationDeps& deps, const std::string& projectCode);

}  // namespace conflux::project_workspaces
