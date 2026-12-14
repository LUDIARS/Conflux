#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "play-feedback/domain/model.hpp"
#include "project-workspaces/domain/model.hpp"
#include "shared/js-record.hpp"
#include "evolution-streams/domain/flow-rules.hpp"
#include "shared/json.hpp"
#include "shared/result.hpp"

namespace conflux::play_feedback {

struct RatingDraft {
  std::string projectCode;
  std::string tideId;
  std::string variantId;
  PlayedBuildRef playedBuild;
  std::string rater;
  JsRecord<double> scores;
  /** Rating['source']: never 'ai'. */
  CommentSource source = CommentSource::CfUi;
};

/** `{ id, at }`: the same shape as evolution_streams::Stamp. */
using RatingStamp = evolution_streams::Stamp;

/**
 * A rating needs a declared scale (no default) and must score every item within range.
 * It is always tied to the played build.
 */
Result<Rating> planRating(const std::optional<project_workspaces::RatingScale>& scale, const RatingDraft& draft,
                          const RatingStamp& stamp);

struct BuildRatingSummary {
  std::string buildId;
  std::string commit;
  std::int64_t count = 0;
  JsRecord<double> averages;
  bool isCurrent = false;
};

/**
 * Summaries are grouped per played build. Only the build equal to `currentBuildId` is
 * marked current, so ratings of an older build are never presented as the latest build's.
 */
std::vector<BuildRatingSummary> summarizeRatings(const std::vector<Rating>& ratings, const std::optional<std::string>& currentBuildId);

void to_json(Json& j, const BuildRatingSummary& v);

}  // namespace conflux::play_feedback
