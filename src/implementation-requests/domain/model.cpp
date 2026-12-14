#include "implementation-requests/domain/model.hpp"

namespace conflux::implementation_requests {

void to_json(Json& j, const RequestAttempt& v) {
  j = Json::object();
  j["at"] = v.at;
  j["result"] = v.result;
  putOpt(j, "detail", v.detail);
}
void from_json(const Json& j, RequestAttempt& v) {
  getReq(j, "at", v.at);
  getReq(j, "result", v.result);
  getOpt(j, "detail", v.detail);
}

void to_json(Json& j, const ImplementationRequest& v) {
  j = Json::object();
  j["id"] = v.id;
  j["projectCode"] = v.projectCode;
  j["tideId"] = v.tideId;
  j["variantId"] = v.variantId;
  j["destinationId"] = v.destinationId;
  j["title"] = v.title;
  j["brief"] = v.brief;
  j["task"] = v.task;
  j["sourceCommentIds"] = v.sourceCommentIds;
  j["selection"] = v.selection;
  j["idempotencyKey"] = v.idempotencyKey;
  j["requestedBy"] = v.requestedBy;
  j["state"] = v.state;
  j["attempts"] = v.attempts;
  j["createdAt"] = v.createdAt;
  j["updatedAt"] = v.updatedAt;
  putOpt(j, "ccSessionId", v.ccSessionId);
  putOpt(j, "ccRunId", v.ccRunId);
  putOpt(j, "harnessSelection", v.harnessSelection);
  v.keyOrder.apply(j);
}
void from_json(const Json& j, ImplementationRequest& v) {
  getReq(j, "id", v.id);
  getReq(j, "projectCode", v.projectCode);
  getReq(j, "tideId", v.tideId);
  getReq(j, "variantId", v.variantId);
  getReq(j, "destinationId", v.destinationId);
  getReq(j, "title", v.title);
  getReq(j, "brief", v.brief);
  getReq(j, "task", v.task);
  getReq(j, "sourceCommentIds", v.sourceCommentIds);
  getReq(j, "selection", v.selection);
  getReq(j, "idempotencyKey", v.idempotencyKey);
  getReq(j, "requestedBy", v.requestedBy);
  getReq(j, "state", v.state);
  getOpt(j, "ccSessionId", v.ccSessionId);
  getOpt(j, "ccRunId", v.ccRunId);
  getOpt(j, "harnessSelection", v.harnessSelection);
  getReq(j, "attempts", v.attempts);
  getReq(j, "createdAt", v.createdAt);
  getReq(j, "updatedAt", v.updatedAt);
  v.keyOrder.capture(j);
}

}  // namespace conflux::implementation_requests
