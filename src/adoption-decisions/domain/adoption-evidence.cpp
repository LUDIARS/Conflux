#include "adoption-decisions/domain/adoption-evidence.hpp"

#include <algorithm>
#include <cmath>
#include <optional>

#include "shared/text.hpp"

namespace conflux::adoption_decisions {

using playable_results::PlaytestOutcome;
using playable_results::PlaytestResult;
using playable_results::TargetResultState;

namespace {

std::optional<double> normalizedScore(const play_feedback::Rating& rating) {
  const double min = rating.scale.min;
  const double max = rating.scale.max;
  const auto& items = rating.scale.items;
  const double range = max - min;
  if (!std::isfinite(range) || range <= 0 || items.empty()) return std::nullopt;
  double total = 0;
  for (const auto& item : items) {
    const double* score = rating.scores.get(item.key);
    if (score == nullptr || !std::isfinite(*score) || *score < min || *score > max) return std::nullopt;
    total += (*score - min) / range;
  }
  return total / static_cast<double>(items.size());
}

}  // namespace

AdoptionEvidence collectAdoptionEvidence(const playable_results::VariantResultStatus& status,
                                         const std::vector<PlaytestResult>& playtests,
                                         const std::vector<play_feedback::Rating>& ratings) {
  const auto& build = status.targetBuild;
  const bool playable = build.has_value() && status.target == TargetResultState::Playable;
  std::vector<const PlaytestResult*> measured;
  if (playable) {
    for (const auto& trial : playtests) {
      if (trial.variantId == build->variantId && trial.buildId == build->id && trial.commit == build->commit &&
          trial.outcome.has_value() && trial.criticalBug.has_value()) {
        measured.push_back(&trial);
      }
    }
  }
  struct Scored {
    std::string id;
    double score;
  };
  std::vector<Scored> scored;
  if (playable) {
    for (const auto& rating : ratings) {
      if (rating.variantId != build->variantId || rating.playedBuild.buildId != build->id || rating.playedBuild.commit != build->commit) {
        continue;
      }
      if (const auto score = normalizedScore(rating)) scored.push_back(Scored{rating.id, *score});
    }
  }
  // Stable summation and evidence ordering keep comparisons and replays deterministic.
  std::stable_sort(scored.begin(), scored.end(), [](const Scored& a, const Scored& b) { return utf16Less(a.id, b.id); });

  AdoptionEvidence evidence;
  evidence.status = status;
  evidence.metrics.target = status.target;
  evidence.metrics.measuredTrials = static_cast<std::int64_t>(measured.size());
  evidence.metrics.ratingCount = static_cast<std::int64_t>(scored.size());
  if (!scored.empty()) {
    double sum = 0;
    for (const auto& s : scored) sum += s.score;
    evidence.metrics.ratingScore = sum / static_cast<double>(scored.size());
  }
  evidence.metrics.criticalBugs =
      std::count_if(measured.begin(), measured.end(), [](const PlaytestResult* t) { return t->criticalBug.value_or(false); });
  if (!measured.empty()) {
    const auto failed =
        std::count_if(measured.begin(), measured.end(), [](const PlaytestResult* t) { return t->outcome == PlaytestOutcome::Failed; });
    evidence.metrics.failureRate = static_cast<double>(failed) / static_cast<double>(measured.size());
  }
  for (const auto* t : measured) evidence.playtestIds.push_back(t->id);
  std::stable_sort(evidence.playtestIds.begin(), evidence.playtestIds.end(),
                   [](const std::string& a, const std::string& b) { return utf16Less(a, b); });
  for (const auto& s : scored) evidence.ratingIds.push_back(s.id);
  return evidence;
}

void to_json(Json& j, const AdoptionEvidence& v) {
  j = Json::object();
  j["status"] = v.status;
  j["metrics"] = v.metrics;
  j["playtestIds"] = v.playtestIds;
  j["ratingIds"] = v.ratingIds;
}

}  // namespace conflux::adoption_decisions
