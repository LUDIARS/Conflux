#include "play-feedback/domain/trace.hpp"

#include <algorithm>
#include <set>

namespace conflux::play_feedback {

CommentTrace traceComment(const std::string& commentId, const FollowUpFacts& facts) {
  CommentTrace trace;
  trace.commentId = commentId;
  for (const auto& s : facts.summaries) {
    if (std::find(s.sourceCommentIds.begin(), s.sourceCommentIds.end(), commentId) != s.sourceCommentIds.end()) {
      trace.summarizedBy.push_back(s.id);
    }
  }
  std::set<std::string> related(trace.summarizedBy.begin(), trace.summarizedBy.end());
  related.insert(commentId);
  auto cites = [&](const std::vector<std::string>& ids) {
    return std::any_of(ids.begin(), ids.end(), [&](const std::string& id) { return related.count(id) != 0; });
  };
  for (const auto& r : facts.requests) {
    if (cites(r.sourceCommentIds)) trace.requests.push_back(TracedRequest{r.id, r.title, r.state});
  }
  for (const auto& d : facts.decisions) {
    if (cites(d.relatedCommentIds)) trace.decisions.push_back(TracedDecision{d.id, d.verdict, d.reason});
  }
  return trace;
}

void to_json(Json& j, const TracedRequest& v) { j = Json{{"id", v.id}, {"title", v.title}, {"state", v.state}}; }
void to_json(Json& j, const TracedDecision& v) { j = Json{{"id", v.id}, {"verdict", v.verdict}, {"reason", v.reason}}; }
void to_json(Json& j, const CommentTrace& v) {
  j = Json::object();
  j["commentId"] = v.commentId;
  j["summarizedBy"] = v.summarizedBy;
  j["requests"] = v.requests;
  j["decisions"] = v.decisions;
}

}  // namespace conflux::play_feedback
