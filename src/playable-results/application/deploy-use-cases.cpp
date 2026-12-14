#include "playable-results/application/deploy-use-cases.hpp"

#include "project-workspaces/application/workspace-use-cases.hpp"

namespace conflux::playable_results {

using project_workspaces::requireWorkspace;

Result<Deployment> deployArtifact(const DeployDeps& deps, const DeployCommand& command, const std::optional<std::string>& actorToken) {
  auto ws = requireWorkspace(deps.workspaces, command.projectCode);
  if (!ws) return ws.failure();
  DeployAuthorizationInput authInput;
  authInput.identity = deps.identity->verify(actorToken);
  authInput.artifact = deps.artifacts->get(command.artifactId);
  if (authInput.artifact) authInput.build = deps.builds->get(authInput.artifact->buildId);
  authInput.settings = ws.value().deploy;
  authInput.command = command;
  auto auth = authorizeDeploy(authInput);
  if (!auth) return auth.failure();

  const DeployStamp stamp{deps.ids->next("deploy"), deps.clock->now()};
  const auto deployment = newDeployment(auth.value(), stamp);
  deps.deployments->put(deployment);
  DeployPayload payload;
  payload.deploymentId = deployment.id;
  payload.environment = deployment.environment;
  payload.artifactUri = auth.value().artifact.uri;
  if (auth.value().artifact.sha256 && !auth.value().artifact.sha256->empty()) payload.artifactSha256 = auth.value().artifact.sha256;
  const auto outcome = deps.deployTarget->deploy(payload);
  const auto updated = applyDeployOutcome(deployment, outcome, deps.clock->now());
  deps.deployments->put(updated);
  return updated;
}

}  // namespace conflux::playable_results
