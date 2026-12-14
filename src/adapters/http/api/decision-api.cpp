#include "adapters/http/api/decision-api.hpp"

#include "adapters/http/request-parsing.hpp"
#include "adapters/http/responses.hpp"
#include "adoption-decisions/application/decision-use-cases.hpp"

namespace conflux::adapters::http {

void registerDecisionApi(Router& router, const AppDeps& deps) {
  router.add("POST", "/api/projects/:code/decisions", [deps](const HttpRequest& req, const RouteParams& p) {
    const Json b = readJson(req);
    const std::string verdict = str(b, "verdict");
    if (verdict != "adopted" && verdict != "declined") throw BadRequestError("verdict must be adopted or declined");
    adoption_decisions::DecisionDraft draft;
    draft.commit = optStr(b, "commit");
    draft.ratingDigest = optStr(b, "ratingDigest");
    draft.projectCode = p.at("code");
    draft.variantId = str(b, "variantId");
    draft.verdict = verdict == "adopted" ? adoption_decisions::Verdict::Adopted : adoption_decisions::Verdict::Declined;
    draft.reason = str(b, "reason");
    draft.decidedBy = str(b, "decidedBy");
    draft.relatedCommentIds = strList(b, "relatedCommentIds");
    return resultResponse(adoption_decisions::decideAdoption(deps, draft), 201);
  });
}

}  // namespace conflux::adapters::http
