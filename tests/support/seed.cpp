#include "support/seed.hpp"

#include "evolution-streams/application/flow-use-cases.hpp"
#include "playable-results/application/build-use-cases.hpp"
#include "project-workspaces/application/workspace-use-cases.hpp"

namespace conflux::testing {

Seeded seedProject(const AppDeps& deps, const SeedOptions& options) {
  auto workspace = unwrap(project_workspaces::configureWorkspace(deps, options.settings ? *options.settings : workspaceInput()));
  if (options.flowEnabled) {
    workspace.flowObservation = project_workspaces::FlowEnabled{"2026-09-18T00:00:00.000Z"};
    deps.workspaces->put(workspace);
  }
  const auto code = workspace.projectCode;
  auto tide = unwrap(evolution_streams::createTide(deps, {code, "rush", "速攻", "短時間で決着する"}));
  evolution_streams::VariantDraft draft;
  draft.projectCode = code;
  draft.tideId = tide.id;
  draft.slug = "combo";
  draft.title = "コンボ型";
  draft.concept_ = "連鎖で加点";
  draft.rules = {{"turn-limit", "10 ターン"}};
  auto variant = unwrap(evolution_streams::createVariant(deps, draft));
  return Seeded{std::move(workspace), std::move(tide), std::move(variant)};
}

playable_results::Build seedPlayableBuild(const AppDeps& deps, const Seeded& seeded, const std::string& commit, double seq) {
  using namespace playable_results;
  BuildEvent event;
  event.dedupeKey = "hook:" + commit;
  event.projectCode = seeded.workspace.projectCode;
  event.variantId = seeded.variant.id;
  event.commit = commit;
  event.seq = seq;
  event.state = BuildState::Succeeded;
  event.artifacts = std::vector<ReportedArtifact>{
      ReportedArtifact{"windows", ArtifactDelivery::Download, "https://builds.example/" + commit + ".zip", std::nullopt, std::nullopt},
      ReportedArtifact{"web", ArtifactDelivery::Deployable, "https://builds.example/" + commit + "-web.zip", std::nullopt, std::nullopt},
  };
  const auto effect = unwrap(ingestBuildEvent(deps, event));
  // `effect.build`: both variants of the effect carry the build.
  return std::visit([](const auto& e) { return e.build; }, effect);
}

}  // namespace conflux::testing
