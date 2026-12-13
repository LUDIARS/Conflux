#include "playable-results/domain/playtest-result.hpp"

namespace conflux::playable_results {

void to_json(Json& j, const PlaytestResult& v) {
  j = Json::object();
  j["id"] = v.id;
  j["projectCode"] = v.projectCode;
  j["variantId"] = v.variantId;
  j["buildId"] = v.buildId;
  j["commit"] = v.commit;
  j["origin"] = v.origin;
  j["summary"] = v.summary;
  j["observedAt"] = v.observedAt;
  putOpt(j, "outcome", v.outcome);
  putOpt(j, "criticalBug", v.criticalBug);
}
void from_json(const Json& j, PlaytestResult& v) {
  getReq(j, "id", v.id);
  getReq(j, "projectCode", v.projectCode);
  getReq(j, "variantId", v.variantId);
  getReq(j, "buildId", v.buildId);
  getReq(j, "commit", v.commit);
  getReq(j, "origin", v.origin);
  getReq(j, "summary", v.summary);
  getReq(j, "observedAt", v.observedAt);
  getOpt(j, "outcome", v.outcome);
  getOpt(j, "criticalBug", v.criticalBug);
}

}  // namespace conflux::playable_results
