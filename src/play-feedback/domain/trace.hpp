#pragma once
#include <string>
#include <vector>

#include "shared/json.hpp"

namespace conflux::play_feedback {

/** Minimal facts about follow-ups that cite a comment, owned by other domains. */
struct FollowUpRequest {
  std::string id;
  std::string title;
  std::string state;
  std::vector<std::string> sourceCommentIds;
};
struct FollowUpDecision {
  std::string id;
  std::string verdict;
  std::string reason;
  std::vector<std::string> relatedCommentIds;
};
struct FollowUpSummary {
  std::string id;
  std::vector<std::string> sourceCommentIds;
};
struct FollowUpFacts {
  std::vector<FollowUpRequest> requests;
  std::vector<FollowUpDecision> decisions;
  std::vector<FollowUpSummary> summaries;
};

struct TracedRequest {
  std::string id;
  std::string title;
  std::string state;
};
struct TracedDecision {
  std::string id;
  std::string verdict;
  std::string reason;
};
struct CommentTrace {
  std::string commentId;
  std::vector<std::string> summarizedBy;
  std::vector<TracedRequest> requests;
  std::vector<TracedDecision> decisions;
};

/**
 * From an original opinion to what it led to (CF-COMMENT-001, CF-UX-3): AI summaries citing it,
 * work requests started from it (directly or via a summary), and adoption decisions citing it.
 */
CommentTrace traceComment(const std::string& commentId, const FollowUpFacts& facts);

void to_json(Json& j, const TracedRequest& v);
void to_json(Json& j, const TracedDecision& v);
void to_json(Json& j, const CommentTrace& v);

}  // namespace conflux::play_feedback
