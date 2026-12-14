#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "adoption-decisions/domain/model.hpp"
#include "evolution-streams/domain/model.hpp"
#include "play-feedback/domain/model.hpp"
#include "playable-results/domain/model.hpp"
#include "shared/json.hpp"
#include "shared/result.hpp"

namespace conflux::adoption_decisions {

inline constexpr std::int64_t TOP_RATED_DEFAULT_LIMIT = 20;
inline constexpr std::int64_t TOP_RATED_MAX_LIMIT = 100;
inline constexpr double TOP_RATED_DEFAULT_MIN_SCORE = 0.75;

struct TopRatedQuery {
  std::int64_t limit = TOP_RATED_DEFAULT_LIMIT;
  double minScore = TOP_RATED_DEFAULT_MIN_SCORE;
  bool operator==(const TopRatedQuery&) const = default;
};

struct TopRatedDecision {
  std::string id;
  Verdict verdict = Verdict::Declined;
  DecisionOrigin origin = DecisionOrigin::Human;
  std::string decidedBy;
  std::string reason;
  std::string decidedAt;
};

struct TopRatedVariant {
  std::string variantId;
  std::string variantSlug;
  std::string variantTitle;
  std::string tideId;
  std::string tideSlug;
  std::string tideTitle;
  evolution_streams::TideStatus tideStatus = evolution_streams::TideStatus::Open;
  std::string targetCommit;
  std::string buildId;
  /** Mean of each rating normalised to 0..1 by its stored scale (same rule as autonomous adoption). */
  double averageScore = 0;
  std::int64_t ratingCount = 0;
  std::optional<TopRatedDecision> latestDecision;
};

/** Parses `limit` / `min_score` query values (null = absent); absent or empty values take the defaults. */
Result<TopRatedQuery> parseTopRatedQuery(const std::optional<std::string>& limit, const std::optional<std::string>& minScore);

struct TopRatedInput {
  std::vector<evolution_streams::Tide> tides;
  std::vector<evolution_streams::Variant> variants;
  std::vector<evolution_streams::Revision> revisions;
  std::vector<playable_results::Build> builds;
  std::vector<playable_results::Artifact> artifacts;
  std::vector<play_feedback::Rating> ratings;
  std::vector<AdoptionDecision> decisions;
  TopRatedQuery query;
};

/**
 * Variants whose target version (latest recorded commit, its latest build) carries valid ratings,
 * best first (CF-TOP-RATED-001). Ratings count only when they were given to that exact playable
 * build and fit their stored scale, as in autonomous adoption; variants without any are left out.
 */
std::vector<TopRatedVariant> rankTopRatedVariants(const TopRatedInput& input);

void to_json(Json& j, const TopRatedQuery& v);
void to_json(Json& j, const TopRatedDecision& v);
void to_json(Json& j, const TopRatedVariant& v);

}  // namespace conflux::adoption_decisions
