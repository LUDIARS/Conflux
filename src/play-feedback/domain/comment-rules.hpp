#pragma once
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include "play-feedback/domain/model.hpp"
#include "evolution-streams/domain/flow-rules.hpp"
#include "shared/json.hpp"
#include "shared/result.hpp"

namespace conflux::play_feedback {

/** The facts about the target variant/build this domain needs, without owning those records. */
struct VariantFacts {
  std::string id;
  std::string projectCode;
  std::string tideId;
};

struct BuildFacts {
  std::string id;
  std::string projectCode;
  std::string variantId;
  std::string commit;
};

struct CommentDraft {
  std::string projectCode;
  std::string variantId;
  std::optional<std::string> revisionId;
  std::optional<std::string> parentId;
  CommentAuthor author;
  std::string body;
  CommentSource source = CommentSource::CfUi;
  std::optional<std::string> playedBuildId;
};

/** UTF-16 code units, as the TypeScript `.length` limit. */
inline constexpr std::size_t MAX_COMMENT_LENGTH = 4000;

/** Binds a played build to a variant; a build of another variant or project is refused. */
Result<PlayedBuildRef> bindPlayedBuild(const VariantFacts& variant, const std::optional<BuildFacts>& build);

struct CommentContext {
  VariantFacts variant;
  std::optional<Comment> parent;
  std::optional<BuildFacts> build;
  /** Comments an AI summary may cite (`sources ?? []`). */
  std::vector<Comment> sources;
};

/** `{ id, at }`: the same shape as evolution_streams::Stamp. */
using CommentStamp = evolution_streams::Stamp;

/**
 * Validates a comment. Very short feedback ("楽しい") is accepted on purpose (CF-UX-1).
 * Replies stay on the parent's variant; AI summaries must cite human comments of the same project.
 */
Result<Comment> planComment(const CommentContext& ctx, const CommentDraft& draft, const CommentStamp& stamp);

struct CommentThread {
  Comment comment;
  std::vector<CommentThread> replies;
};

/** Groups comments into reply threads in chronological order. */
std::vector<CommentThread> buildThreads(const std::vector<Comment>& comments);

void to_json(Json& j, const CommentThread& v);

}  // namespace conflux::play_feedback
