#pragma once
#include <cstdint>
#include <optional>
#include <string>

#include "adoption-decisions/domain/model.hpp"
#include "playable-results/domain/result-status.hpp"
#include "project-workspaces/domain/autonomous-adoption-policy.hpp"
#include "shared/json.hpp"

namespace conflux::adoption_decisions {

struct TrialMetrics {
  playable_results::TargetResultState target = playable_results::TargetResultState::NoTarget;
  std::int64_t measuredTrials = 0;
  std::int64_t ratingCount = 0;
  std::optional<double> ratingScore;
  std::int64_t criticalBugs = 0;
  double failureRate = 0;
};

struct Assessment {
  AutomaticVerdict verdict = AutomaticVerdict::Hold;
  std::string rationale;
};

Assessment assessAdoption(const project_workspaces::AutonomousAdoptionPolicy& policy, const TrialMetrics& evidence);

void to_json(Json& j, const TrialMetrics& v);
void to_json(Json& j, const Assessment& v);

}  // namespace conflux::adoption_decisions
