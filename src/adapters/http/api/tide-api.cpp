#include "adapters/http/api/tide-api.hpp"

#include <variant>

#include "adapters/http/hook-auth.hpp"
#include "adapters/http/request-parsing.hpp"
#include "adapters/http/responses.hpp"
#include "adoption-decisions/application/top-rated-variants.hpp"
#include "adoption-decisions/domain/top-rated.hpp"
#include "evolution-streams/application/tide-closure.hpp"
#include "evolution-streams/domain/model.hpp"
#include "evolution-streams/domain/slug.hpp"
#include "project-workspaces/application/workspace-use-cases.hpp"

namespace conflux::adapters::http {

void registerTideApi(Router& router, const AppDeps& deps) {
  const HookAccess access{deps.hookToken, deps.mode};

  router.add("POST", "/api/projects/:code/tides/:slug/close", [deps, access](const HttpRequest& req, const RouteParams& params) {
    if (auto denied = checkHookToken(req, access)) return *denied;
    const auto slug = evolution_streams::validateSlug("潮流", params.at("slug"));
    if (!slug.ok()) throw BadRequestError(slug.error().message);
    const Json body = readJson(req);
    const auto origin = parseEnum<evolution_streams::ProposalOrigin>(str(body, "origin"));
    if (!origin) throw BadRequestError("origin must be human|ai|system");
    evolution_streams::TideClosureDraft draft;
    draft.reason = str(body, "reason");
    draft.origin = *origin;
    draft.closedBy = str(body, "closedBy");
    const auto result = evolution_streams::closeTide(deps, params.at("code"), slug.value(), draft);
    if (!result.ok()) return resultResponse(result);
    const evolution_streams::Tide& tide = evolution_streams::closedTideOf(result.value());
    Json out{{"tide", tide}};
    if (tide.closure) out["closure"] = *tide.closure;  // `closure: undefined` is dropped by JSON.stringify
    out["alreadyClosed"] = std::holds_alternative<evolution_streams::TideAlreadyClosed>(result.value());
    return jsonResponse(200, out);
  });

  router.add("GET", "/api/projects/:code/tides", [deps](const HttpRequest&, const RouteParams& params) {
    const std::string& code = params.at("code");
    const auto workspace = project_workspaces::requireWorkspace(deps.workspaces, code);
    if (!workspace.ok()) return resultResponse(workspace);
    Json tides = Json::array();
    for (const auto& tide : deps.tides->listByProject(code)) tides.push_back(evolution_streams::withTideStatus(tide));
    return jsonResponse(200, Json{{"tides", tides}});
  });

  router.add("GET", "/api/projects/:code/variants/top-rated", [deps](const HttpRequest& req, const RouteParams& params) {
    const auto query = adoption_decisions::parseTopRatedQuery(req.query.get("limit"), req.query.get("min_score"));
    if (!query.ok()) return resultResponse(query);
    return resultResponse(adoption_decisions::loadTopRatedVariants(deps, params.at("code"), query.value()));
  }, {"limit", "min_score"});
}

}  // namespace conflux::adapters::http
