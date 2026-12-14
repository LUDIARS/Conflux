#pragma once
#include <string>
#include <vector>

#include "adoption-decisions/domain/auto-adoption-rules.hpp"
#include "play-feedback/domain/model.hpp"
#include "playable-results/domain/playtest-result.hpp"
#include "playable-results/domain/result-status.hpp"
#include "shared/json.hpp"

namespace conflux::adoption_decisions {

struct AdoptionEvidence {
  playable_results::VariantResultStatus status;
  TrialMetrics metrics;
  std::vector<std::string> playtestIds;
  std::vector<std::string> ratingIds;
};

/**
 * Trials and ratings of exactly the target playable build. A rating counts with its score
 * normalised to 0..1 by its own stored scale, and only when every item fits that scale.
 */
AdoptionEvidence collectAdoptionEvidence(const playable_results::VariantResultStatus& status,
                                         const std::vector<playable_results::PlaytestResult>& playtests,
                                         const std::vector<play_feedback::Rating>& ratings);

void to_json(Json& j, const AdoptionEvidence& v);

}  // namespace conflux::adoption_decisions
