#include "playable-results/domain/result-status.hpp"

#include <algorithm>

#include "shared/text.hpp"
#include "augur/contract_runtime.hpp" /* augur-inject:import:6573f72b */
#include "../../../contracts/variant-result-status.contract.hpp" /* augur-inject:contract-predicate:d20e1389 */

namespace conflux::playable_results {

namespace {

TargetResultState stateOf(BuildState state) {
  switch (state) {
    case BuildState::Requested: return TargetResultState::Requested;
    case BuildState::Running: return TargetResultState::Running;
    case BuildState::Failed: return TargetResultState::Failed;
    case BuildState::Unknown: return TargetResultState::Unknown;
    case BuildState::NotConnected: return TargetResultState::NotConnected;
    case BuildState::Succeeded: break;
  }
  return TargetResultState::Playable;  // not reached: succeeded is decided by artifacts
}

}  // namespace

VariantResultStatus variantResultStatus(const VariantResultInput& input) { return ::augur::invoke_observed(::augur::ContractSpec{"C-11", "e530d91e", "src/playable-results/domain/result-status.cpp:25"}, contracts::variant_result_status_checks, [&]() -> VariantResultStatus { /* augur-inject:contract-wrap:e530d91e */
  std::vector<const Build*> builds;
  for (const auto& b : input.builds) {
    if (b.variantId == input.variantId) builds.push_back(&b);
  }
  std::stable_sort(builds.begin(), builds.end(), [](const Build* a, const Build* b) { return utf16Less(a->requestedAt, b->requestedAt); });
  auto artifactsOf = [&](const Build& build) {
    std::vector<Artifact> out;
    for (const auto& a : input.artifacts) {
      if (a.buildId == build.id) out.push_back(a);
    }
    return out;
  };

  VariantResultStatus status;
  const Build* lastPlayableBuild = nullptr;
  for (const auto* b : builds) {
    if (b->state == BuildState::Succeeded && !artifactsOf(*b).empty()) lastPlayableBuild = b;
  }
  if (lastPlayableBuild != nullptr) {
    status.lastPlayable = PlayableSnapshot{*lastPlayableBuild, artifactsOf(*lastPlayableBuild),
                                           input.targetCommit.has_value() && lastPlayableBuild->commit == *input.targetCommit};
  }

  if (!input.targetCommit || input.targetCommit->empty()) {
    status.target = TargetResultState::NoTarget;
    return status;
  }
  status.targetCommit = input.targetCommit;
  const Build* targetBuild = nullptr;
  for (const auto* b : builds) {
    if (b->commit == *input.targetCommit) targetBuild = b;
  }
  if (targetBuild == nullptr) {
    status.target = TargetResultState::NotBuilt;
    return status;
  }
  status.targetArtifacts = artifactsOf(*targetBuild);
  status.target = targetBuild->state == BuildState::Succeeded
                      ? (!status.targetArtifacts.empty() ? TargetResultState::Playable : TargetResultState::SucceededWithoutArtifact)
                      : stateOf(targetBuild->state);
  status.targetBuild = *targetBuild;
  return status;
}, input); /* augur-inject:contract-end:e530d91e */ }

bool isResultComplete(const VariantResultStatus& status) { return status.target == TargetResultState::Playable; }

std::string describeTargetState(TargetResultState state) {
  switch (state) {
    case TargetResultState::NoTarget: return "対象コミット未記録";
    case TargetResultState::NotBuilt: return "未ビルド";
    case TargetResultState::Requested: return "ビルド依頼中";
    case TargetResultState::Running: return "ビルド中";
    case TargetResultState::Failed: return "ビルド失敗";
    case TargetResultState::Unknown: return "ビルド結果不明 (照合が必要)";
    case TargetResultState::NotConnected: return "ビルド経路未接続";
    case TargetResultState::SucceededWithoutArtifact: return "ビルド成功だが成果物なし (未完了)";
    case TargetResultState::Playable: return "試遊可能";
  }
  return "";
}

void to_json(Json& j, const PlayableSnapshot& v) {
  j = Json::object();
  j["build"] = v.build;
  j["artifacts"] = v.artifacts;
  j["isTarget"] = v.isTarget;
}

void to_json(Json& j, const VariantResultStatus& v) {
  j = Json::object();
  putOpt(j, "targetCommit", v.targetCommit);
  j["target"] = v.target;
  putOpt(j, "targetBuild", v.targetBuild);
  j["targetArtifacts"] = v.targetArtifacts;
  putOpt(j, "lastPlayable", v.lastPlayable);
}

}  // namespace conflux::playable_results
