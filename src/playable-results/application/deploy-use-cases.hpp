#pragma once
#include <memory>
#include <optional>
#include <string>

#include "playable-results/domain/deploy-authorization.hpp"
#include "playable-results/domain/model.hpp"
#include "playable-results/ports.hpp"
#include "project-workspaces/domain/model.hpp"
#include "shared/record-store.hpp"
#include "shared/result.hpp"
#include "shared/runtime.hpp"

namespace conflux::playable_results {

struct DeployDeps {
  std::shared_ptr<RecordStore<project_workspaces::ProjectWorkspace>> workspaces;
  std::shared_ptr<RecordStore<Build>> builds;
  std::shared_ptr<RecordStore<Artifact>> artifacts;
  std::shared_ptr<RecordStore<Deployment>> deployments;
  std::shared_ptr<CcIdentityGateway> identity;
  std::shared_ptr<DeployGateway> deployTarget;
  std::shared_ptr<Clock> clock;
  std::shared_ptr<IdGenerator> ids;

  DeployDeps() = default;
  template <class D>
  DeployDeps(const D& d)  // NOLINT(google-explicit-constructor)
      : workspaces(d.workspaces),
        builds(d.builds),
        artifacts(d.artifacts),
        deployments(d.deployments),
        identity(d.identity),
        deployTarget(d.deployTarget),
        clock(d.clock),
        ids(d.ids) {}
};

/** Verifies the caller with Cc on every call, then records and executes the deploy. */
Result<Deployment> deployArtifact(const DeployDeps& deps, const DeployCommand& command, const std::optional<std::string>& actorToken);

}  // namespace conflux::playable_results
