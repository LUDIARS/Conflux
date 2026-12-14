#include "adapters/http/api/results-api.hpp"

#include "adapters/http/request-parsing.hpp"
#include "adapters/http/responses.hpp"
#include "playable-results/application/build-use-cases.hpp"
#include "playable-results/application/deploy-use-cases.hpp"

namespace conflux::adapters::http {

void registerResultsApi(Router& router, const AppDeps& deps) {
  router.add("POST", "/api/projects/:code/builds/:buildId/retry", [deps](const HttpRequest&, const RouteParams& p) {
    return resultResponse(playable_results::retryBuild(deps, {p.at("code"), p.at("buildId")}), 201);
  });

  /** Manager-or-above check runs here on every call; the UI check is not trusted alone. */
  router.add("POST", "/api/projects/:code/deployments", [deps](const HttpRequest& req, const RouteParams& p) {
    const Json b = readJson(req);
    playable_results::DeployCommand command;
    command.projectCode = p.at("code");
    command.artifactId = str(b, "artifactId");
    command.environment = str(b, "environment");
    command.confirmArtifactId = str(b, "confirmArtifactId");
    command.confirmEnvironment = str(b, "confirmEnvironment");
    return resultResponse(playable_results::deployArtifact(deps, command, bearerToken(req)), 201);
  });
}

}  // namespace conflux::adapters::http
