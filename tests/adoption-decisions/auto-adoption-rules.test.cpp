#include <doctest/doctest.h>

#include "adoption-decisions/domain/auto-adoption-rules.hpp"

using namespace conflux;
using namespace conflux::adoption_decisions;
using conflux::playable_results::TargetResultState;
using conflux::project_workspaces::AutonomousAdoptionPolicy;
using conflux::project_workspaces::DEFAULT_AUTONOMOUS_ADOPTION;

namespace {

AutonomousAdoptionPolicy enabledPolicy() {
  AutonomousAdoptionPolicy p = DEFAULT_AUTONOMOUS_ADOPTION;
  p.enabled = true;
  return p;
}

const TrialMetrics threshold{TargetResultState::Playable, 5, 3, 0.75, 0, 0.2};

}  // namespace

TEST_CASE("adopts at the inclusive rating, critical bug, and failure limits") {
  const auto policy = enabledPolicy();
  CHECK(assessAdoption(policy, threshold).verdict == AutomaticVerdict::Adopt);
  TrialMetrics m = threshold;
  m.measuredTrials = 3;
  m.failureRate = 0;
  CHECK(assessAdoption(policy, m).verdict == AutomaticVerdict::Adopt);
  CHECK(assessAdoption(policy, threshold).rationale == "採用基準を充足（試遊 5 件、平均評価 0.75、失敗率 0.2、重大障害 0 件）");
}

TEST_CASE("holds on disabled policy, unplayable builds, and insufficient evidence") {
  const auto policy = enabledPolicy();
  CHECK(assessAdoption(DEFAULT_AUTONOMOUS_ADOPTION, threshold).verdict == AutomaticVerdict::Hold);
  for (const auto target : {TargetResultState::Failed, TargetResultState::NoTarget, TargetResultState::Running,
                            TargetResultState::SucceededWithoutArtifact}) {
    TrialMetrics m = threshold;
    m.target = target;
    INFO(toString(target));
    CHECK(assessAdoption(policy, m).verdict == AutomaticVerdict::Hold);
  }
  TrialMetrics fewTrials = threshold;
  fewTrials.measuredTrials = 2;
  fewTrials.failureRate = 1;
  CHECK(assessAdoption(policy, fewTrials).verdict == AutomaticVerdict::Hold);
  TrialMetrics fewRatings = threshold;
  fewRatings.ratingCount = 2;
  CHECK(assessAdoption(policy, fewRatings).verdict == AutomaticVerdict::Hold);
  TrialMetrics noScore = threshold;
  noScore.ratingScore = std::nullopt;
  CHECK(assessAdoption(policy, noScore).verdict == AutomaticVerdict::Hold);
}

TEST_CASE("rejects safety violations and ratings below the adoption threshold") {
  const auto policy = enabledPolicy();
  TrialMetrics bug = threshold;
  bug.measuredTrials = 1;
  bug.criticalBugs = 1;
  CHECK(assessAdoption(policy, bug).verdict == AutomaticVerdict::Reject);
  TrialMetrics failing = threshold;
  failing.failureRate = 0.21;
  CHECK(assessAdoption(policy, failing).verdict == AutomaticVerdict::Reject);
  CHECK(assessAdoption(policy, failing).rationale == "試遊失敗率が上限を超過（0.21 > 0.2）");
  TrialMetrics low = threshold;
  low.ratingScore = 0.74;
  CHECK(assessAdoption(policy, low).verdict == AutomaticVerdict::Reject);
}
