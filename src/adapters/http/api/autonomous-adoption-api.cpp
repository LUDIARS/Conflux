#include "adapters/http/api/autonomous-adoption-api.hpp"

#include <variant>

#include "adapters/http/hook-auth.hpp"
#include "adapters/http/request-parsing.hpp"
#include "adapters/http/responses.hpp"
#include "adoption-decisions/application/auto-evaluate.hpp"
#include "adoption-decisions/application/autonomous-adoption-status.hpp"
#include "evolution-streams/application/proposal-intake.hpp"
#include "project-workspaces/application/autonomous-adoption-settings.hpp"

namespace conflux::adapters::http {

void registerAutonomousAdoptionApi(Router& router, const AppDeps& deps) {
  const HookAccess access{deps.hookToken, deps.mode};

  router.add("POST", "/api/hooks/proposals", [deps, access](const HttpRequest& req, const RouteParams&) {
    if (auto denied = checkHookToken(req, access)) return *denied;
    const Json body = readJson(req);
    const auto origin = parseEnum<evolution_streams::ProposalOrigin>(str(body, "origin"));
    if (!origin) throw BadRequestError("origin must be human|ai|system");
    evolution_streams::ProposalDraft draft;
    draft.targetTide = optStr(body, "targetTide");
    draft.proposalId = str(body, "proposalId");
    draft.projectCode = str(body, "projectCode");
    draft.title = str(body, "title");
    draft.summary = str(body, "summary");
    draft.origin = *origin;
    draft.evidence = strList(body, "evidence");
    const auto result = evolution_streams::receiveProposal(deps, draft);
    return resultResponse(result, result.ok() && std::holds_alternative<evolution_streams::CreatedProposal>(result.value()) ? 201 : 200);
  });

  router.add("PUT", "/api/projects/:code/autonomous-adoption/policy", [deps, access](const HttpRequest& req, const RouteParams& params) {
    if (auto denied = checkHookToken(req, access)) return *denied;
    return resultResponse(project_workspaces::configureAutonomousAdoption(deps, params.at("code"), readJson(req)));
  });

  router.add("POST", "/api/projects/:code/variants/:id/auto-evaluate", [deps, access](const HttpRequest& req, const RouteParams& params) {
    if (auto denied = checkHookToken(req, access)) return *denied;
    return resultResponse(adoption_decisions::evaluateVariant(deps, params.at("code"), params.at("id")));
  });

  router.add("GET", "/api/projects/:code/autonomous-adoption", [deps, access](const HttpRequest& req, const RouteParams& params) {
    if (auto denied = checkHookToken(req, access)) return *denied;
    return resultResponse(adoption_decisions::readAutonomousAdoptionStatus(deps, params.at("code")));
  });
}

}  // namespace conflux::adapters::http
