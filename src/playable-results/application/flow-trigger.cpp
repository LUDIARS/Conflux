#include "playable-results/application/flow-trigger.hpp"

#include <algorithm>

#include "evolution-streams/domain/branch-naming.hpp"

namespace conflux::playable_results {

Result<TriggerDecision> onRevisionRecorded(const BuildDeps& deps, const evolution_streams::Revision& revision) {
  const auto& commit = revision.gitRef.commit;
  if (!commit || commit->empty()) return TriggerDecision{TriggerSkipped{"コミット未記録"}};
  const auto ws = deps.workspaces->get(revision.projectCode);
  if (!ws || std::find(ws->build.triggers.begin(), ws->build.triggers.end(), project_workspaces::BuildTrigger::VariantMainlineUpdated) ==
                 ws->build.triggers.end()) {
    return TriggerDecision{TriggerSkipped{"本流更新のビルド契機が未設定"}};
  }
  if (!ws->branchNaming) return TriggerDecision{TriggerSkipped{"本流ブランチの命名が未設定"}};
  const auto tide = deps.tides->get(revision.tideId);
  const auto variant = deps.variants->get(revision.variantId);
  if (!tide || !variant) return TriggerDecision{TriggerSkipped{"潮流/亜流が見つからない"}};
  if (revision.gitRef.branch != evolution_streams::mainlineBranchName(*ws->branchNaming, tide->slug, variant->slug)) {
    return TriggerDecision{TriggerSkipped{"本流以外のブランチの改修"}};
  }
  auto build = requestFlowBuild(deps, FlowBuildInput{revision.projectCode, revision.variantId, *commit, BuildOrigin::VariantMainlineUpdated});
  if (!build) return build.failure();
  return TriggerDecision{TriggerRequested{build.value()}};
}

void to_json(Json& j, const TriggerRequested& v) {
  j = Json::object();
  j["kind"] = "requested";
  j["build"] = v.build;
}

void to_json(Json& j, const TriggerSkipped& v) {
  j = Json::object();
  j["kind"] = "skipped";
  j["reason"] = v.reason;
}

void to_json(Json& j, const TriggerDecision& v) {
  std::visit([&j](const auto& alt) { to_json(j, alt); }, v);
}

}  // namespace conflux::playable_results
