#pragma once
#include <optional>
#include <string>
#include <vector>

#include "evolution-streams/domain/branch-naming.hpp"
#include "project-workspaces/domain/model.hpp"
#include "shared/result.hpp"

namespace conflux::project_workspaces {

struct WorkspaceSettingsInput {
  std::string projectCode;
  std::string name;
  std::string ccProjectCode;
  std::optional<evolution_streams::BranchNamingPolicy> branchNaming;
  std::vector<SpawnDestination> spawnDestinations;
  std::optional<RatingScale> ratingScale;
  BuildSettings build;
  DeploySettings deploy;
  bool debugIntake = false;
};

/**
 * Validates a workspace's Cf-owned settings. Rv/GitHub workflow selection is deliberately
 * absent: it is Cc's setting and Cf Flow must not change it (CF-PROJECT-001).
 * Settled defaults (2026-09-20) fill in naming, rating scale, build and deploy environments
 * when the input says nothing about them.
 */
Result<ProjectWorkspace> planWorkspace(const std::optional<ProjectWorkspace>& existing, const WorkspaceSettingsInput& input,
                                       const std::string& now);

Result<evolution_streams::BranchNamingPolicy> requireBranchNaming(const ProjectWorkspace& ws);

bool isFlowEnabled(const FlowObservation& observation);

std::string describeFlowObservation(const FlowObservation& observation);

/** Debug-screen posts are accepted only for projects Cc reports as Cf Flow AND that opted in. */
bool canIngestDebugFeedback(const ProjectWorkspace& ws);

std::optional<SpawnDestination> findDestination(const ProjectWorkspace& ws, const std::string& destinationId);

}  // namespace conflux::project_workspaces
