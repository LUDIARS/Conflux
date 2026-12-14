#include "playable-results/domain/model.hpp"

namespace conflux::playable_results {

std::optional<project_workspaces::BuildTrigger> triggerOf(BuildOrigin origin) {
  switch (origin) {
    case BuildOrigin::VariantMainlineUpdated: return project_workspaces::BuildTrigger::VariantMainlineUpdated;
    case BuildOrigin::WorkBranchSubmitted: return project_workspaces::BuildTrigger::WorkBranchSubmitted;
    default: return std::nullopt;
  }
}

BuildOrigin originOf(project_workspaces::BuildTrigger trigger) {
  return trigger == project_workspaces::BuildTrigger::WorkBranchSubmitted ? BuildOrigin::WorkBranchSubmitted
                                                                         : BuildOrigin::VariantMainlineUpdated;
}

void to_json(Json& j, const Build& v) {
  j = Json::object();
  j["id"] = v.id;
  j["projectCode"] = v.projectCode;
  j["tideId"] = v.tideId;
  j["variantId"] = v.variantId;
  j["commit"] = v.commit;
  j["origin"] = v.origin;
  j["dedupeKey"] = v.dedupeKey;
  putOpt(j, "retryOf", v.retryOf);
  j["state"] = v.state;
  j["eventSeq"] = jsonNumber(v.eventSeq);
  j["requestedAt"] = v.requestedAt;
  j["updatedAt"] = v.updatedAt;
  putOpt(j, "logUri", v.logUri);
  putOpt(j, "failureSummary", v.failureSummary);
  v.keyOrder.apply(j);
}
void from_json(const Json& j, Build& v) {
  getReq(j, "id", v.id);
  getReq(j, "projectCode", v.projectCode);
  getReq(j, "tideId", v.tideId);
  getReq(j, "variantId", v.variantId);
  getReq(j, "commit", v.commit);
  getReq(j, "origin", v.origin);
  getReq(j, "dedupeKey", v.dedupeKey);
  getOpt(j, "retryOf", v.retryOf);
  getReq(j, "state", v.state);
  getReq(j, "eventSeq", v.eventSeq);
  getOpt(j, "logUri", v.logUri);
  getOpt(j, "failureSummary", v.failureSummary);
  getReq(j, "requestedAt", v.requestedAt);
  getReq(j, "updatedAt", v.updatedAt);
  v.keyOrder.capture(j);
}

void to_json(Json& j, const Artifact& v) {
  j = Json::object();
  j["id"] = v.id;
  j["projectCode"] = v.projectCode;
  j["buildId"] = v.buildId;
  j["tideId"] = v.tideId;
  j["variantId"] = v.variantId;
  j["commit"] = v.commit;
  j["platform"] = v.platform;
  j["delivery"] = v.delivery;
  j["uri"] = v.uri;
  putOpt(j, "sha256", v.sha256);
  putOptNumber(j, "sizeBytes", v.sizeBytes);
  j["createdAt"] = v.createdAt;
}
void from_json(const Json& j, Artifact& v) {
  getReq(j, "id", v.id);
  getReq(j, "projectCode", v.projectCode);
  getReq(j, "buildId", v.buildId);
  getReq(j, "tideId", v.tideId);
  getReq(j, "variantId", v.variantId);
  getReq(j, "commit", v.commit);
  getReq(j, "platform", v.platform);
  getReq(j, "delivery", v.delivery);
  getReq(j, "uri", v.uri);
  getOpt(j, "sha256", v.sha256);
  getOpt(j, "sizeBytes", v.sizeBytes);
  getReq(j, "createdAt", v.createdAt);
}

void to_json(Json& j, const Deployment& v) {
  j = Json::object();
  j["id"] = v.id;
  j["projectCode"] = v.projectCode;
  j["artifactId"] = v.artifactId;
  j["buildId"] = v.buildId;
  j["variantId"] = v.variantId;
  j["environment"] = v.environment;
  j["actorId"] = v.actorId;
  j["actorRoles"] = v.actorRoles;
  j["state"] = v.state;
  j["requestedAt"] = v.requestedAt;
  j["updatedAt"] = v.updatedAt;
  putOpt(j, "detail", v.detail);
  v.keyOrder.apply(j);
}
void from_json(const Json& j, Deployment& v) {
  getReq(j, "id", v.id);
  getReq(j, "projectCode", v.projectCode);
  getReq(j, "artifactId", v.artifactId);
  getReq(j, "buildId", v.buildId);
  getReq(j, "variantId", v.variantId);
  getReq(j, "environment", v.environment);
  getReq(j, "actorId", v.actorId);
  getReq(j, "actorRoles", v.actorRoles);
  getReq(j, "state", v.state);
  getOpt(j, "detail", v.detail);
  getReq(j, "requestedAt", v.requestedAt);
  getReq(j, "updatedAt", v.updatedAt);
  v.keyOrder.capture(j);
}

}  // namespace conflux::playable_results
