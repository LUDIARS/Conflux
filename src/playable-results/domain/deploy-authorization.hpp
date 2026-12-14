#pragma once
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include "playable-results/domain/model.hpp"
#include "project-workspaces/domain/model.hpp"
#include "shared/external-outcome.hpp"
#include "evolution-streams/domain/flow-rules.hpp"
#include "shared/json.hpp"
#include "shared/result.hpp"

namespace conflux::playable_results {

/** Identity as verified by Cc at request time. Cc is the source of truth for roles. `status`: 'verified'. */
struct IdentityVerified {
  std::string actorId;
  std::vector<std::string> roles;
};
/** `status: 'unauthenticated'`. */
struct IdentityUnauthenticated {
  std::string reason;
};
/** `status: 'unavailable'`. */
struct IdentityUnavailable {
  std::string reason;
};
using IdentityVerification = std::variant<IdentityVerified, IdentityUnauthenticated, IdentityUnavailable>;

struct DeployCommand {
  std::string projectCode;
  std::string artifactId;
  std::string environment;
  /** The caller must echo the artifact and environment it reviewed (UI confirmation, enforced in the API too). */
  std::string confirmArtifactId;
  std::string confirmEnvironment;
};

struct AuthorizedDeploy {
  std::string actorId;
  std::vector<std::string> actorRoles;
  Artifact artifact;
  Build build;
  std::string environment;
};

struct DeployAuthorizationInput {
  project_workspaces::DeploySettings settings;
  IdentityVerification identity;
  DeployCommand command;
  std::optional<Artifact> artifact;
  std::optional<Build> build;
};

/**
 * Manager-or-above deploy check (CF-DEPLOY-001). Runs on every API call, not only in the UI.
 * An unreachable Cc, an undecided role mapping or an undeclared environment all deny.
 * A successful build alone never deploys: a human command is always required.
 */
Result<AuthorizedDeploy> authorizeDeploy(const DeployAuthorizationInput& input);

/** `{ id, at }`: the same shape as evolution_streams::Stamp. */
using DeployStamp = evolution_streams::Stamp;

Deployment newDeployment(const AuthorizedDeploy& auth, const DeployStamp& stamp);

/** Unknown stays unknown; only an explicit acceptance from the deploy target is success. */
template <class T>
Deployment applyDeployOutcome(const Deployment& deployment, const ExternalOutcome<T>& outcome, const std::string& at) {
  Deployment next = deployment;
  next.updatedAt = at;
  if (std::holds_alternative<Accepted<T>>(outcome)) {
    next.state = DeploymentState::Succeeded;
  } else if (const auto* rejected = std::get_if<Rejected>(&outcome)) {
    next.state = DeploymentState::Failed;
    next.detail = rejected->detail;
  } else if (const auto* notConnected = std::get_if<NotConnected>(&outcome)) {
    next.state = DeploymentState::NotConnected;
    next.detail = notConnected->reason;
  } else {
    next.state = DeploymentState::Unknown;
    next.detail = std::get<UnknownOutcome>(outcome).reason;
  }
  return next;
}

void to_json(Json& j, const IdentityVerification& v);
void to_json(Json& j, const AuthorizedDeploy& v);

}  // namespace conflux::playable_results
