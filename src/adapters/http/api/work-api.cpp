#include "adapters/http/api/work-api.hpp"

#include "adapters/http/request-parsing.hpp"
#include "adapters/http/responses.hpp"
#include "flow-isolation/application/selection-use-cases.hpp"
#include "implementation-requests/application/request-use-cases.hpp"

namespace conflux::adapters::http {

void registerWorkApi(Router& router, const AppDeps& deps) {
  router.add("POST", "/api/projects/:code/requests", [deps](const HttpRequest& req, const RouteParams& p) {
    const Json b = readJson(req);
    implementation_requests::RequestDraft draft;
    draft.projectCode = p.at("code");
    draft.variantId = str(b, "variantId");
    draft.destinationId = str(b, "destinationId");
    draft.title = str(b, "title");
    draft.brief = str(b, "brief");
    draft.task = str(b, "task");
    draft.sourceCommentIds = strList(b, "sourceCommentIds");
    draft.requestedBy = str(b, "requestedBy");
    return resultResponse(implementation_requests::requestImplementation(deps, draft), 201);
  });

  router.add("POST", "/api/projects/:code/requests/:requestId/reconcile", [deps](const HttpRequest& req, const RouteParams& p) {
    const Json b = readJson(req);
    const auto resend = b.find("resendIfAbsent");
    implementation_requests::ReconcileInput input{p.at("code"), p.at("requestId"), resend != b.end() && resend->is_boolean() && resend->get<bool>()};
    return resultResponse(implementation_requests::reconcileRequest(deps, input));
  });

  /** Registers a flow selection for an existing Cc session (e.g. one a human started in Cc). */
  router.add("POST", "/api/projects/:code/selections", [deps](const HttpRequest& req, const RouteParams& p) {
    const Json b = readJson(req);
    flow_isolation::SessionSelectionInput input;
    input.projectCode = p.at("code");
    input.variantId = str(b, "variantId");
    input.task = str(b, "task");
    input.sessionId = str(b, "sessionId");
    return resultResponse(flow_isolation::selectFlowForSession(deps, input), 201);
  });
}

}  // namespace conflux::adapters::http
