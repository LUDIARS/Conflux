#include "play-feedback/application/feedback-use-cases.hpp"

#include <vector>

#include "evolution-streams/application/flow-use-cases.hpp"
#include "play-feedback/domain/rating-rules.hpp"
#include "project-workspaces/application/workspace-use-cases.hpp"
#include "project-workspaces/domain/workspace-rules.hpp"
#include "shared/text.hpp"

namespace conflux::play_feedback {

using evolution_streams::requireVariant;
using evolution_streams::Stamp;
using project_workspaces::requireWorkspace;

namespace {

std::optional<BuildFacts> buildFacts(const std::shared_ptr<RecordStore<playable_results::Build>>& builds,
                                     const std::optional<std::string>& buildId) {
  if (!buildId || buildId->empty()) return std::nullopt;
  const auto b = builds->get(*buildId);
  if (!b) return std::nullopt;
  return BuildFacts{b->id, b->projectCode, b->variantId, b->commit};
}

VariantFacts factsOf(const evolution_streams::Variant& v) { return VariantFacts{v.id, v.projectCode, v.tideId}; }

}  // namespace

Result<Comment> postComment(const FeedbackDeps& deps, const CommentDraft& draft) {
  auto ws = requireWorkspace(deps.workspaces, draft.projectCode);
  if (!ws) return ws.failure();
  auto variant = requireVariant(deps.variants, draft.projectCode, draft.variantId);
  if (!variant) return variant.failure();
  const auto parent = draft.parentId && !draft.parentId->empty() ? deps.comments->get(*draft.parentId) : std::nullopt;
  const auto build = buildFacts(deps.builds, draft.playedBuildId);
  CommentContext ctx;
  ctx.variant = factsOf(variant.value());
  ctx.parent = parent;
  ctx.build = build;
  if (std::holds_alternative<AiSummaryAuthor>(draft.author)) ctx.sources = deps.comments->listByProject(draft.projectCode);
  const Stamp stamp{deps.ids->next("comment"), deps.clock->now()};
  auto planned = planComment(ctx, draft, stamp);
  if (!planned) return planned;
  deps.comments->put(planned.value());
  return planned;
}

Result<Rating> rateVariant(const FeedbackDeps& deps, const RateInput& input, CommentSource source) {
  auto ws = requireWorkspace(deps.workspaces, input.projectCode);
  if (!ws) return ws.failure();
  auto variant = requireVariant(deps.variants, input.projectCode, input.variantId);
  if (!variant) return variant.failure();
  auto played = bindPlayedBuild(factsOf(variant.value()), buildFacts(deps.builds, input.playedBuildId));
  if (!played) return played.failure();
  RatingDraft draft;
  draft.projectCode = input.projectCode;
  draft.tideId = variant.value().tideId;
  draft.variantId = variant.value().id;
  draft.playedBuild = played.value();
  draft.rater = input.rater;
  draft.scores = input.scores;
  draft.source = source;
  const Stamp stamp{deps.ids->next("rating"), deps.clock->now()};
  auto planned = planRating(ws.value().ratingScale, draft, stamp);
  if (!planned) return planned;
  deps.ratings->put(planned.value());
  return planned;
}

Result<DebugFeedbackResult> ingestDebugFeedback(const FeedbackDeps& deps, const DebugFeedbackInput& input) {
  auto ws = requireWorkspace(deps.workspaces, input.claim.projectCode);
  if (!ws) return ws.failure();
  const auto variant = deps.variants->get(input.claim.variantId);
  const auto build = buildFacts(deps.builds, input.claim.buildId);
  DebugPostInput post;
  post.intakeOpen = project_workspaces::canIngestDebugFeedback(ws.value());
  if (variant) post.variant = factsOf(*variant);
  post.build = build;
  post.claim = input.claim;
  auto admitted = admitDebugPost(post);
  if (!admitted) return admitted.failure();

  const auto now = deps.clock->now();
  std::optional<Result<Comment>> comment;
  if (input.body && !jsTrim(*input.body).empty()) {
    CommentContext ctx;
    ctx.variant = admitted.value().variant;
    ctx.build = build;
    CommentDraft draft;
    draft.projectCode = input.claim.projectCode;
    draft.variantId = input.claim.variantId;
    draft.author = HumanAuthor{input.player};
    draft.body = *input.body;
    draft.source = CommentSource::DebugScreen;
    draft.playedBuildId = input.claim.buildId;
    const Stamp stamp{deps.ids->next("comment"), now};
    comment.emplace(planComment(ctx, draft, stamp));
  }
  if (comment && !comment->ok()) return comment->failure();
  std::optional<Result<Rating>> rating;
  if (input.scores) {
    RatingDraft draft;
    draft.projectCode = input.claim.projectCode;
    draft.tideId = admitted.value().variant.tideId;
    draft.variantId = admitted.value().variant.id;
    draft.playedBuild = admitted.value().playedBuild;
    draft.rater = input.player;
    draft.scores = *input.scores;
    draft.source = CommentSource::DebugScreen;
    const Stamp stamp{deps.ids->next("rating"), now};
    rating.emplace(planRating(ws.value().ratingScale, draft, stamp));
  }
  if (rating && !rating->ok()) return rating->failure();
  if (!comment && !rating) return fail("empty_post", "コメントか評価のどちらかが必要です");

  DebugFeedbackResult stored;
  if (comment) {
    deps.comments->put(comment->value());
    stored.comment = comment->value();
  }
  if (rating) {
    deps.ratings->put(rating->value());
    stored.rating = rating->value();
  }
  return stored;
}

void to_json(Json& j, const DebugFeedbackResult& v) {
  j = Json::object();
  putOpt(j, "comment", v.comment);
  putOpt(j, "rating", v.rating);
}

}  // namespace conflux::play_feedback
