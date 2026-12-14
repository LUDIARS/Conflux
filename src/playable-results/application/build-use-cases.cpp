#include "playable-results/application/build-use-cases.hpp"

#include "cc-management-feed/application/signal-use-cases.hpp"
#include "cc-management-feed/domain/outcome-signals.hpp"
#include "evolution-streams/application/flow-use-cases.hpp"
#include "evolution-streams/domain/branch-naming.hpp"
#include "playable-results/domain/build-requests.hpp"
#include "project-workspaces/application/workspace-use-cases.hpp"
#include "shared/js-json.hpp"

namespace conflux::playable_results {

using evolution_streams::requireTide;
using evolution_streams::requireVariant;
using project_workspaces::ProjectWorkspace;
using project_workspaces::requireWorkspace;

namespace {

Build sendBuild(const BuildDeps& deps, const ProjectWorkspace& ws, const evolution_streams::Tide& tide,
                const evolution_streams::Variant& variant, const Build& build) {
  // Persist before sending so a crash mid-request leaves a `requested` record to reconcile.
  deps.builds->put(build);
  BuildRequestPayload payload;
  payload.dedupeKey = build.dedupeKey;
  payload.ccProjectCode = ws.ccProjectCode;
  payload.tide = tide.slug;
  payload.variant = variant.slug;
  payload.commit = build.commit;
  if (ws.branchNaming) payload.branch = evolution_streams::mainlineBranchName(*ws.branchNaming, tide.slug, variant.slug);
  payload.platforms = ws.build.platforms;
  const auto outcome = deps.buildTrigger->requestBuild(payload);
  const auto updated = applyBuildRequestOutcome(build, outcome, deps.clock->now());
  deps.builds->put(updated);
  return updated;
}

Result<BuildEventEffect> persistBuildEvent(const BuildDeps& deps, const BuildEvent& event) {
  auto ws = requireWorkspace(deps.workspaces, event.projectCode);
  if (!ws) return ws.failure();
  auto variant = requireVariant(deps.variants, event.projectCode, event.variantId);
  if (!variant) return variant.failure();
  const auto builds = deps.builds->listByProject(event.projectCode);
  const auto now = deps.clock->now();
  std::optional<Build> found;
  for (const auto& b : builds) {
    if (b.dedupeKey == event.dedupeKey) {
      found = b;
      break;
    }
  }
  Build build;
  if (found) {
    build = *found;
  } else {
    build.id = deps.ids->next("build");
    build.projectCode = event.projectCode;
    build.tideId = variant.value().tideId;
    build.variantId = variant.value().id;
    build.commit = event.commit;
    build.origin = BuildOrigin::HookReported;
    build.dedupeKey = event.dedupeKey;
    build.state = BuildState::Requested;
    build.eventSeq = 0;
    build.requestedAt = now;
    build.updatedAt = now;
  }
  auto effect = applyBuildEvent(build, event, [&deps] { return deps.ids->next("artifact"); }, now);
  if (!effect) return effect;
  if (const auto* applied = std::get_if<BuildEventApplied>(&effect.value())) {
    deps.builds->put(applied->build);
    for (const auto& artifact : applied->artifacts) deps.artifacts->put(artifact);
  }
  return effect;
}

}  // namespace

Result<Build> requestFlowBuild(const BuildDeps& deps, const FlowBuildInput& input) {
  auto ws = requireWorkspace(deps.workspaces, input.projectCode);
  if (!ws) return ws.failure();
  auto variant = requireVariant(deps.variants, input.projectCode, input.variantId);
  if (!variant) return variant.failure();
  auto tide = requireTide(deps.tides, input.projectCode, variant.value().tideId);
  if (!tide) return tide.failure();
  const auto existing = deps.builds->listByProject(input.projectCode);
  const BuildStamp stamp{deps.ids->next("build"), deps.clock->now()};
  auto plan = planFlowBuild(existing, ws.value().build,
                            BuildTarget{input.projectCode, tide.value().id, variant.value().id, input.commit}, input.origin, stamp);
  if (!plan) return plan.failure();
  if (const auto* existingPlan = std::get_if<BuildRequestExisting>(&plan.value())) return existingPlan->build;
  return sendBuild(deps, ws.value(), tide.value(), variant.value(), buildOf(plan.value()));
}

Result<Build> retryBuild(const BuildDeps& deps, const RetryBuildInput& input) {
  auto ws = requireWorkspace(deps.workspaces, input.projectCode);
  if (!ws) return ws.failure();
  const auto failed = deps.builds->get(input.buildId);
  if (!failed || failed->projectCode != input.projectCode) return fail("build_not_found", "ビルドがこのプロジェクトにありません");
  auto variant = requireVariant(deps.variants, input.projectCode, failed->variantId);
  if (!variant) return variant.failure();
  auto tide = requireTide(deps.tides, input.projectCode, variant.value().tideId);
  if (!tide) return tide.failure();
  const auto builds = deps.builds->listByProject(input.projectCode);
  const BuildStamp stamp{deps.ids->next("build"), deps.clock->now()};
  auto retry = planRetry(builds, *failed, stamp);
  if (!retry) return retry;
  return sendBuild(deps, ws.value(), tide.value(), variant.value(), retry.value());
}

Result<BuildEventEffect> ingestBuildEvent(const BuildEventDeps& deps, const BuildEvent& event) {
  return deps.buildsSerial->run(jsJsonStringify(Json::array({event.projectCode, event.dedupeKey})), [&]() -> Result<BuildEventEffect> {
    auto effect = persistBuildEvent(deps, event);
    if (effect) {
      if (const auto* applied = std::get_if<BuildEventApplied>(&effect.value())) {
        const auto signal = cc_management_feed::buildSignal(applied->build);
        if (signal) cc_management_feed::queueStoredSignal(deps, *signal);
      }
    }
    return effect;
  });
}

}  // namespace conflux::playable_results
