#pragma once
#include <memory>
#include <optional>
#include <string>

#include "evolution-streams/domain/model.hpp"
#include "play-feedback/domain/comment-rules.hpp"
#include "play-feedback/domain/debug-intake.hpp"
#include "play-feedback/domain/model.hpp"
#include "playable-results/domain/model.hpp"
#include "project-workspaces/domain/model.hpp"
#include "shared/js-record.hpp"
#include "shared/json.hpp"
#include "shared/record-store.hpp"
#include "shared/result.hpp"
#include "shared/runtime.hpp"

namespace conflux::play_feedback {

struct FeedbackDeps {
  std::shared_ptr<RecordStore<project_workspaces::ProjectWorkspace>> workspaces;
  std::shared_ptr<RecordStore<evolution_streams::Variant>> variants;
  std::shared_ptr<RecordStore<playable_results::Build>> builds;
  std::shared_ptr<RecordStore<Comment>> comments;
  std::shared_ptr<RecordStore<Rating>> ratings;
  std::shared_ptr<Clock> clock;
  std::shared_ptr<IdGenerator> ids;

  FeedbackDeps() = default;
  template <class D>
  FeedbackDeps(const D& d)  // NOLINT(google-explicit-constructor)
      : workspaces(d.workspaces),
        variants(d.variants),
        builds(d.builds),
        comments(d.comments),
        ratings(d.ratings),
        clock(d.clock),
        ids(d.ids) {}
};

/** Posts a comment, reply or AI summary from the Cf UI/API. */
Result<Comment> postComment(const FeedbackDeps& deps, const CommentDraft& draft);

struct RateInput {
  std::string projectCode;
  std::string variantId;
  std::string playedBuildId;
  std::string rater;
  JsRecord<double> scores;
};

/** Rates a variant against the build that was actually played. `source` is Rating['source'] (never Ai). */
Result<Rating> rateVariant(const FeedbackDeps& deps, const RateInput& input, CommentSource source = CommentSource::CfUi);

/**
 * `DebugPostInput` of the TS version's feedback use cases. Renamed because the domain's debug-intake already
 * declares a `DebugPostInput` in this namespace.
 */
struct DebugFeedbackInput {
  DebugBuildClaim claim;
  std::string player;
  std::optional<std::string> body;
  std::optional<JsRecord<double>> scores;
};

/** `{ comment?, rating? }`. */
struct DebugFeedbackResult {
  std::optional<Comment> comment;
  std::optional<Rating> rating;
};

/**
 * Debug-screen intake: the same comment/rating model as the Cf UI, admitted only for
 * Cf Flow projects and bound to the build the game reports. Validates everything before
 * storing anything so a half-accepted post does not happen.
 */
Result<DebugFeedbackResult> ingestDebugFeedback(const FeedbackDeps& deps, const DebugFeedbackInput& input);

void to_json(Json& j, const DebugFeedbackResult& v);

}  // namespace conflux::play_feedback
