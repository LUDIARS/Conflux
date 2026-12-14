#include "evolution-streams/domain/model.hpp"

namespace conflux::evolution_streams {

TideStatus tideStatus(const Tide& tide) {
  return tide.status == TideStatus::Closed ? TideStatus::Closed : TideStatus::Open;
}

Tide withTideStatus(const Tide& tide) {
  Tide out = tide;
  out.status = tideStatus(tide);
  return out;
}

void to_json(Json& j, const TideClosure& v) {
  j = Json::object();
  j["reason"] = v.reason;
  j["origin"] = v.origin;
  j["closedBy"] = v.closedBy;
  j["closedAt"] = v.closedAt;
}
void from_json(const Json& j, TideClosure& v) {
  getReq(j, "reason", v.reason);
  getReq(j, "origin", v.origin);
  getReq(j, "closedBy", v.closedBy);
  getReq(j, "closedAt", v.closedAt);
}

void to_json(Json& j, const Tide& v) {
  j = Json::object();
  j["id"] = v.id;
  j["projectCode"] = v.projectCode;
  j["slug"] = v.slug;
  j["title"] = v.title;
  j["concept"] = v.concept_;
  putOpt(j, "status", v.status);
  j["createdAt"] = v.createdAt;
  putOpt(j, "closure", v.closure);
  v.keyOrder.apply(j);
}
void from_json(const Json& j, Tide& v) {
  getReq(j, "id", v.id);
  getReq(j, "projectCode", v.projectCode);
  getReq(j, "slug", v.slug);
  getReq(j, "title", v.title);
  getReq(j, "concept", v.concept_);
  getOpt(j, "status", v.status);
  getOpt(j, "closure", v.closure);
  getReq(j, "createdAt", v.createdAt);
  v.keyOrder.capture(j);
}

void to_json(Json& j, const RuleEntry& v) {
  j = Json::object();
  j["key"] = v.key;
  j["text"] = v.text;
}
void from_json(const Json& j, RuleEntry& v) {
  getReq(j, "key", v.key);
  getReq(j, "text", v.text);
}

void to_json(Json& j, const BranchPoint& v) {
  j = Json::object();
  j["variantId"] = v.variantId;
  putOpt(j, "commit", v.commit);
}
void from_json(const Json& j, BranchPoint& v) {
  getReq(j, "variantId", v.variantId);
  getOpt(j, "commit", v.commit);
}

void to_json(Json& j, const VariantProposal& v) {
  j = Json::object();
  j["id"] = v.id;
  j["origin"] = v.origin;
  j["evidence"] = v.evidence;
}
void from_json(const Json& j, VariantProposal& v) {
  getReq(j, "id", v.id);
  getReq(j, "origin", v.origin);
  getReq(j, "evidence", v.evidence);
}

void to_json(Json& j, const Variant& v) {
  j = Json::object();
  j["id"] = v.id;
  j["projectCode"] = v.projectCode;
  j["tideId"] = v.tideId;
  j["slug"] = v.slug;
  j["title"] = v.title;
  j["concept"] = v.concept_;
  j["rules"] = v.rules;
  putOpt(j, "branchedFrom", v.branchedFrom);
  j["createdAt"] = v.createdAt;
  putOpt(j, "proposal", v.proposal);
  v.keyOrder.apply(j);
}
void from_json(const Json& j, Variant& v) {
  getReq(j, "id", v.id);
  getReq(j, "projectCode", v.projectCode);
  getReq(j, "tideId", v.tideId);
  getReq(j, "slug", v.slug);
  getReq(j, "title", v.title);
  getReq(j, "concept", v.concept_);
  getReq(j, "rules", v.rules);
  getOpt(j, "branchedFrom", v.branchedFrom);
  getOpt(j, "proposal", v.proposal);
  getReq(j, "createdAt", v.createdAt);
  v.keyOrder.capture(j);
}

void to_json(Json& j, const RuleChange& v) {
  j = Json::object();
  j["key"] = v.key;
  putOpt(j, "before", v.before);
  putOpt(j, "after", v.after);
}
void from_json(const Json& j, RuleChange& v) {
  getReq(j, "key", v.key);
  getOpt(j, "before", v.before);
  getOpt(j, "after", v.after);
}

void to_json(Json& j, const GitReference& v) {
  j = Json::object();
  j["branch"] = v.branch;
  putOpt(j, "commit", v.commit);
}
void from_json(const Json& j, GitReference& v) {
  getReq(j, "branch", v.branch);
  getOpt(j, "commit", v.commit);
}

void to_json(Json& j, const Revision& v) {
  j = Json::object();
  j["id"] = v.id;
  j["projectCode"] = v.projectCode;
  j["tideId"] = v.tideId;
  j["variantId"] = v.variantId;
  j["intent"] = v.intent;
  j["summary"] = v.summary;
  j["ruleChanges"] = v.ruleChanges;
  j["gitRef"] = v.gitRef;
  j["createdAt"] = v.createdAt;
}
void from_json(const Json& j, Revision& v) {
  getReq(j, "id", v.id);
  getReq(j, "projectCode", v.projectCode);
  getReq(j, "tideId", v.tideId);
  getReq(j, "variantId", v.variantId);
  getReq(j, "intent", v.intent);
  getReq(j, "summary", v.summary);
  getReq(j, "ruleChanges", v.ruleChanges);
  getReq(j, "gitRef", v.gitRef);
  getReq(j, "createdAt", v.createdAt);
}

}  // namespace conflux::evolution_streams
