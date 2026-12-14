#pragma once
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include "project-workspaces/domain/model.hpp"
#include "shared/js-key-order.hpp"
#include "shared/js-record.hpp"
#include "shared/json.hpp"

namespace conflux::play_feedback {

/** The exact build a person played; a rating/comment stays tied to it even after newer builds. */
struct PlayedBuildRef {
  std::string buildId;
  std::string commit;
  bool operator==(const PlayedBuildRef&) const = default;
};

/**
 * Human originals and AI organisation are different authors, so an AI summary can never
 * be mistaken for what a player actually wrote (CF-COMMENT-001).
 */
struct HumanAuthor {
  std::string name;
  bool operator==(const HumanAuthor&) const = default;
};
struct AiSummaryAuthor {
  std::string agent;
  std::vector<std::string> sourceCommentIds;
  bool operator==(const AiSummaryAuthor&) const = default;
};
/** `kind`: 'human' | 'ai-summary'. */
using CommentAuthor = std::variant<HumanAuthor, AiSummaryAuthor>;

/** 'cf-ui' | 'debug-screen' | 'ai'. Ratings never carry 'ai'. */
enum class CommentSource { CfUi, DebugScreen, Ai };

}  // namespace conflux::play_feedback

CONFLUX_ENUM_STRINGS(conflux::play_feedback::CommentSource,
                     {conflux::play_feedback::CommentSource::CfUi, "cf-ui"},
                     {conflux::play_feedback::CommentSource::DebugScreen, "debug-screen"},
                     {conflux::play_feedback::CommentSource::Ai, "ai"})

namespace conflux::play_feedback {

struct Comment {
  std::string id;
  std::string projectCode;
  std::string tideId;
  std::string variantId;
  std::optional<std::string> revisionId;
  std::optional<std::string> parentId;
  CommentAuthor author;
  std::string body;
  CommentSource source = CommentSource::CfUi;
  std::optional<PlayedBuildRef> playedBuild;
  std::string createdAt;
  bool operator==(const Comment&) const = default;
};

struct Rating {
  std::string id;
  std::string projectCode;
  std::string tideId;
  std::string variantId;
  PlayedBuildRef playedBuild;
  std::string rater;
  JsRecord<double> scores;
  /** Scale as it was when rated; the project scale may change later. */
  project_workspaces::RatingScale scale;
  /** Exclude<CommentSource, 'ai'>. */
  CommentSource source = CommentSource::CfUi;
  std::string createdAt;
  /** Stored property order (bookkeeping for JSON output; see shared/js-key-order.hpp). */
  JsKeyOrder keyOrder{};
  bool operator==(const Rating&) const = default;
};

void to_json(Json& j, const PlayedBuildRef& v);
void from_json(const Json& j, PlayedBuildRef& v);
void to_json(Json& j, const CommentAuthor& v);
void from_json(const Json& j, CommentAuthor& v);
void to_json(Json& j, const Comment& v);
void from_json(const Json& j, Comment& v);
void to_json(Json& j, const Rating& v);
void from_json(const Json& j, Rating& v);

}  // namespace conflux::play_feedback
