#pragma once
#include <optional>
#include <string>

#include "evolution-streams/domain/model.hpp"
#include "shared/json.hpp"

namespace conflux::playable_results {

/** 'human' | 'ai' | 'system'. */
using PlaytestOrigin = evolution_streams::ProposalOrigin;

enum class PlaytestOutcome { Passed, Failed };

}  // namespace conflux::playable_results

CONFLUX_ENUM_STRINGS(conflux::playable_results::PlaytestOutcome,
                     {conflux::playable_results::PlaytestOutcome::Passed, "passed"},
                     {conflux::playable_results::PlaytestOutcome::Failed, "failed"})

namespace conflux::playable_results {

/** A trial of a recorded build, reported by a trusted hook caller. */
struct PlaytestResult {
  std::string id;
  std::string projectCode;
  std::string variantId;
  std::string buildId;
  std::string commit;
  PlaytestOrigin origin = PlaytestOrigin::Human;
  std::string summary;
  std::string observedAt;
  std::optional<PlaytestOutcome> outcome;
  std::optional<bool> criticalBug;
  bool operator==(const PlaytestResult&) const = default;
};

void to_json(Json& j, const PlaytestResult& v);
void from_json(const Json& j, PlaytestResult& v);

}  // namespace conflux::playable_results
