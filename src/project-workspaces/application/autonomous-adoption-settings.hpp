#pragma once
#include <string>

#include "project-workspaces/application/workspace-use-cases.hpp"
#include "project-workspaces/domain/autonomous-adoption-policy.hpp"
#include "shared/json.hpp"
#include "shared/result.hpp"

namespace conflux::project_workspaces {

/** `input` is the request body object (`Record<string, unknown>`). */
Result<AutonomousAdoptionPolicy> configureAutonomousAdoption(const WorkspaceDeps& deps, const std::string& projectCode, const Json& input);

}  // namespace conflux::project_workspaces
