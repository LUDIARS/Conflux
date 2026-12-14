#include "play-feedback/domain/model.hpp"

#include <stdexcept>

namespace conflux::play_feedback {

void to_json(Json& j, const PlayedBuildRef& v) {
  j = Json::object();
  j["buildId"] = v.buildId;
  j["commit"] = v.commit;
}
void from_json(const Json& j, PlayedBuildRef& v) {
  getReq(j, "buildId", v.buildId);
  getReq(j, "commit", v.commit);
}

void to_json(Json& j, const CommentAuthor& v) {
  j = Json::object();
  if (const auto* h = std::get_if<HumanAuthor>(&v)) {
    j["kind"] = "human";
    j["name"] = h->name;
  } else {
    const auto& a = std::get<AiSummaryAuthor>(v);
    j["kind"] = "ai-summary";
    j["agent"] = a.agent;
    j["sourceCommentIds"] = a.sourceCommentIds;
  }
}
void from_json(const Json& j, CommentAuthor& v) {
  std::string kind;
  getReq(j, "kind", kind);
  if (kind == "human") {
    HumanAuthor h;
    getReq(j, "name", h.name);
    v = std::move(h);
  } else if (kind == "ai-summary") {
    AiSummaryAuthor a;
    getReq(j, "agent", a.agent);
    getReq(j, "sourceCommentIds", a.sourceCommentIds);
    v = std::move(a);
  } else {
    throw std::runtime_error("unknown CommentAuthor kind: " + kind);
  }
}

void to_json(Json& j, const Comment& v) {
  j = Json::object();
  j["id"] = v.id;
  j["projectCode"] = v.projectCode;
  j["tideId"] = v.tideId;
  j["variantId"] = v.variantId;
  putOpt(j, "revisionId", v.revisionId);
  putOpt(j, "parentId", v.parentId);
  j["author"] = v.author;
  j["body"] = v.body;
  j["source"] = v.source;
  putOpt(j, "playedBuild", v.playedBuild);
  j["createdAt"] = v.createdAt;
}
void from_json(const Json& j, Comment& v) {
  getReq(j, "id", v.id);
  getReq(j, "projectCode", v.projectCode);
  getReq(j, "tideId", v.tideId);
  getReq(j, "variantId", v.variantId);
  getOpt(j, "revisionId", v.revisionId);
  getOpt(j, "parentId", v.parentId);
  getReq(j, "author", v.author);
  getReq(j, "body", v.body);
  getReq(j, "source", v.source);
  getOpt(j, "playedBuild", v.playedBuild);
  getReq(j, "createdAt", v.createdAt);
}

void to_json(Json& j, const Rating& v) {
  j = Json::object();
  j["id"] = v.id;
  j["projectCode"] = v.projectCode;
  j["tideId"] = v.tideId;
  j["variantId"] = v.variantId;
  j["playedBuild"] = v.playedBuild;
  j["rater"] = v.rater;
  j["scores"] = v.scores;
  j["source"] = v.source;
  j["scale"] = v.scale;
  j["createdAt"] = v.createdAt;
  v.keyOrder.apply(j);
}
void from_json(const Json& j, Rating& v) {
  getReq(j, "id", v.id);
  getReq(j, "projectCode", v.projectCode);
  getReq(j, "tideId", v.tideId);
  getReq(j, "variantId", v.variantId);
  getReq(j, "playedBuild", v.playedBuild);
  getReq(j, "rater", v.rater);
  getReq(j, "scores", v.scores);
  getReq(j, "scale", v.scale);
  getReq(j, "source", v.source);
  getReq(j, "createdAt", v.createdAt);
  v.keyOrder.capture(j);
}

}  // namespace conflux::play_feedback
