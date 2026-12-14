#include "cc-management-feed/domain/model.hpp"

namespace conflux::cc_management_feed {

void to_json(Json& j, const ManagementSignal& v) {
  j = Json::object();
  j["eventKey"] = v.eventKey;
  j["kind"] = v.kind;
  j["projectCode"] = v.projectCode;
  j["targetKey"] = v.targetKey;
  j["origin"] = v.origin;
  j["summary"] = v.summary;
  j["observedAt"] = v.observedAt;
}
void from_json(const Json& j, ManagementSignal& v) {
  getReq(j, "eventKey", v.eventKey);
  getReq(j, "kind", v.kind);
  getReq(j, "projectCode", v.projectCode);
  getReq(j, "targetKey", v.targetKey);
  getReq(j, "origin", v.origin);
  getReq(j, "summary", v.summary);
  getReq(j, "observedAt", v.observedAt);
}

void to_json(Json& j, const OutboxEntry& v) {
  j = Json::object();
  j["id"] = v.id;
  j["projectCode"] = v.projectCode;
  j["signal"] = v.signal;
  j["status"] = v.status;
  j["attempts"] = v.attempts;
  j["nextAttemptAt"] = v.nextAttemptAt;
  j["createdAt"] = v.createdAt;
  j["updatedAt"] = v.updatedAt;
  putOpt(j, "lastResult", v.lastResult);
  v.keyOrder.apply(j);
}
void from_json(const Json& j, OutboxEntry& v) {
  getReq(j, "id", v.id);
  getReq(j, "projectCode", v.projectCode);
  getReq(j, "signal", v.signal);
  getReq(j, "status", v.status);
  getReq(j, "attempts", v.attempts);
  getReq(j, "nextAttemptAt", v.nextAttemptAt);
  getOpt(j, "lastResult", v.lastResult);
  getReq(j, "createdAt", v.createdAt);
  getReq(j, "updatedAt", v.updatedAt);
  v.keyOrder.capture(j);
}

}  // namespace conflux::cc_management_feed
