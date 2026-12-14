#include "adoption-decisions/domain/auto-adoption-rules.hpp"

#include "shared/js-number.hpp"
#include "augur/contract_runtime.hpp" /* augur-inject:import:9bbc09f0 */
#include "../../../contracts/assess-adoption.contract.hpp" /* augur-inject:contract-predicate:ac77460c */

namespace conflux::adoption_decisions {

Assessment assessAdoption(const project_workspaces::AutonomousAdoptionPolicy& policy, const TrialMetrics& evidence) { return ::augur::invoke_observed(::augur::ContractSpec{"C-23", "cfa02005", "src/adoption-decisions/domain/auto-adoption-rules.cpp:7"}, contracts::assess_adoption_checks, [&]() -> Assessment { /* augur-inject:contract-wrap:cfa02005 */
  using playable_results::TargetResultState;
  auto n = [](double v) { return jsNumberToString(v); };
  auto i = [](std::int64_t v) { return std::to_string(v); };
  if (!policy.enabled) return {AutomaticVerdict::Hold, "自動採否は無効です"};
  if (evidence.target != TargetResultState::Playable) {
    return {AutomaticVerdict::Hold, "対象版の試遊可能ビルド待ち（" + std::string(toString(evidence.target)) + "）"};
  }
  if (evidence.criticalBugs > policy.maxCriticalBugs) {
    return {AutomaticVerdict::Reject,
            "重大障害を報告した試遊が上限を超過（" + i(evidence.criticalBugs) + "/" + i(policy.maxCriticalBugs) + " 件）"};
  }
  if (evidence.measuredTrials < policy.minPlaytests) {
    return {AutomaticVerdict::Hold, "計測済み試遊が不足（" + i(evidence.measuredTrials) + "/" + i(policy.minPlaytests) + " 件）"};
  }
  if (evidence.failureRate > policy.maxFailureRate) {
    return {AutomaticVerdict::Reject, "試遊失敗率が上限を超過（" + n(evidence.failureRate) + " > " + n(policy.maxFailureRate) + "）"};
  }
  if (!evidence.ratingScore || evidence.ratingCount < policy.minRatings) {
    return {AutomaticVerdict::Hold, "有効な評価が不足（" + i(evidence.ratingCount) + "/" + i(policy.minRatings) + " 件）"};
  }
  if (*evidence.ratingScore < policy.minRatingScore) {
    return {AutomaticVerdict::Reject, "平均評価が下限未満（" + n(*evidence.ratingScore) + " < " + n(policy.minRatingScore) + "）"};
  }
  return {AutomaticVerdict::Adopt, "採用基準を充足（試遊 " + i(evidence.measuredTrials) + " 件、平均評価 " + n(*evidence.ratingScore) +
                                       "、失敗率 " + n(evidence.failureRate) + "、重大障害 " + i(evidence.criticalBugs) + " 件）"};
}, policy, evidence); /* augur-inject:contract-end:cfa02005 */ }

void to_json(Json& j, const TrialMetrics& v) {
  j = Json::object();
  j["target"] = v.target;
  j["measuredTrials"] = v.measuredTrials;
  j["ratingCount"] = v.ratingCount;
  putOptNumber(j, "ratingScore", v.ratingScore);
  j["criticalBugs"] = v.criticalBugs;
  j["failureRate"] = jsonNumber(v.failureRate);
}

void to_json(Json& j, const Assessment& v) {
  j = Json::object();
  j["verdict"] = v.verdict;
  j["rationale"] = v.rationale;
}

}  // namespace conflux::adoption_decisions
