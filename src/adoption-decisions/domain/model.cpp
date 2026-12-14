#include "adoption-decisions/domain/model.hpp"

#include <stdexcept>

namespace conflux::adoption_decisions {

const char* integrationState(const IntegrationStatus& status) {
  switch (status.index()) {
    case 0: return "not_applicable";
    case 1: return "awaiting";
    case 2: return "integrated";
    default: return "integration_failed";
  }
}

void to_json(Json& j, const AutomaticDecisionTrace& v) {
  j = Json::object();
  j["verdict"] = v.verdict;
  j["fingerprint"] = v.fingerprint;
  j["playtestIds"] = v.playtestIds;
  j["ratingIds"] = v.ratingIds;
}
void from_json(const Json& j, AutomaticDecisionTrace& v) {
  getReq(j, "verdict", v.verdict);
  getReq(j, "fingerprint", v.fingerprint);
  getReq(j, "playtestIds", v.playtestIds);
  getReq(j, "ratingIds", v.ratingIds);
}

void to_json(Json& j, const IntegrationStatus& v) {
  j = Json::object();
  j["state"] = integrationState(v);
  if (const auto* integrated = std::get_if<IntegrationIntegrated>(&v)) {
    j["source"] = integrated->source;
    j["ref"] = integrated->ref;
    j["reportedAt"] = integrated->reportedAt;
  } else if (const auto* failed = std::get_if<IntegrationFailed>(&v)) {
    j["source"] = failed->source;
    j["detail"] = failed->detail;
    j["reportedAt"] = failed->reportedAt;
  }
}
void from_json(const Json& j, IntegrationStatus& v) {
  std::string state;
  getReq(j, "state", state);
  if (state == "not_applicable") {
    v = IntegrationNotApplicable{};
  } else if (state == "awaiting") {
    v = IntegrationAwaiting{};
  } else if (state == "integrated") {
    IntegrationIntegrated s;
    getReq(j, "source", s.source);
    getReq(j, "ref", s.ref);
    getReq(j, "reportedAt", s.reportedAt);
    v = std::move(s);
  } else if (state == "integration_failed") {
    IntegrationFailed s;
    getReq(j, "source", s.source);
    getReq(j, "detail", s.detail);
    getReq(j, "reportedAt", s.reportedAt);
    v = std::move(s);
  } else {
    throw std::runtime_error("unknown IntegrationStatus state: " + state);
  }
}

void to_json(Json& j, const AdoptionTarget& v) {
  j = Json::object();
  putOpt(j, "commit", v.commit);
  putOpt(j, "buildId", v.buildId);
  j["artifactIds"] = v.artifactIds;
}
void from_json(const Json& j, AdoptionTarget& v) {
  getOpt(j, "commit", v.commit);
  getOpt(j, "buildId", v.buildId);
  getReq(j, "artifactIds", v.artifactIds);
}

void to_json(Json& j, const AdoptionDecision& v) {
  j = Json::object();
  j["id"] = v.id;
  j["projectCode"] = v.projectCode;
  j["tideId"] = v.tideId;
  j["variantId"] = v.variantId;
  j["verdict"] = v.verdict;
  j["target"] = v.target;
  j["reason"] = v.reason;
  j["decidedBy"] = v.decidedBy;
  j["relatedCommentIds"] = v.relatedCommentIds;
  putOpt(j, "ratingDigest", v.ratingDigest);
  j["integration"] = v.integration;
  j["decidedAt"] = v.decidedAt;
  putOpt(j, "origin", v.origin);
  putOpt(j, "automation", v.automation);
  v.keyOrder.apply(j);
}
void from_json(const Json& j, AdoptionDecision& v) {
  getReq(j, "id", v.id);
  getReq(j, "projectCode", v.projectCode);
  getReq(j, "tideId", v.tideId);
  getReq(j, "variantId", v.variantId);
  getReq(j, "verdict", v.verdict);
  getReq(j, "target", v.target);
  getReq(j, "reason", v.reason);
  getReq(j, "decidedBy", v.decidedBy);
  getOpt(j, "origin", v.origin);
  getOpt(j, "automation", v.automation);
  getReq(j, "relatedCommentIds", v.relatedCommentIds);
  getOpt(j, "ratingDigest", v.ratingDigest);
  getReq(j, "integration", v.integration);
  getReq(j, "decidedAt", v.decidedAt);
  v.keyOrder.capture(j);
}

}  // namespace conflux::adoption_decisions
