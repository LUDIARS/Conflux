#pragma once
#include <optional>
#include <string>
#include <variant>

#include "augur/contract_runtime.hpp"
#include "contracts/contract-support.hpp"
#include "project-workspaces/domain/workspace-rules.hpp"

/** C-9: configuring Cf never flips the Cc-owned Cf Flow observation and never starts as enabled. */
namespace contracts {
inline const auto plan_workspace_checks = augur::post_only(
    [](const conflux::Result<conflux::project_workspaces::ProjectWorkspace>& result,
       const std::optional<conflux::project_workspaces::ProjectWorkspace>& existing,
       const conflux::project_workspaces::WorkspaceSettingsInput&, const std::string&) -> augur::Verdict {
      using namespace conflux::project_workspaces;
      if (!result.ok()) return augur::pass();
      if (!existing) {
        return support::holds(!std::holds_alternative<FlowEnabled>(result.value().flowObservation), "new workspace claims enabled");
      }
      // JSON.stringify equality of the two observations: same state and the same fields.
      return support::holds(result.value().flowObservation == existing->flowObservation, "observation changed by settings");
    });
}  // namespace contracts
