#pragma once
#include <memory>
#include <string>

#include "cc-management-feed/domain/model.hpp"
#include "evolution-streams/domain/model.hpp"
#include "playable-results/domain/build-events.hpp"
#include "playable-results/domain/model.hpp"
#include "playable-results/ports.hpp"
#include "project-workspaces/domain/model.hpp"
#include "shared/record-store.hpp"
#include "shared/result.hpp"
#include "shared/runtime.hpp"
#include "shared/serial-by-key.hpp"

namespace conflux::playable_results {

struct BuildDeps {
  std::shared_ptr<RecordStore<project_workspaces::ProjectWorkspace>> workspaces;
  std::shared_ptr<RecordStore<evolution_streams::Tide>> tides;
  std::shared_ptr<RecordStore<evolution_streams::Variant>> variants;
  std::shared_ptr<RecordStore<Build>> builds;
  std::shared_ptr<RecordStore<Artifact>> artifacts;
  std::shared_ptr<BuildTriggerGateway> buildTrigger;
  std::shared_ptr<Clock> clock;
  std::shared_ptr<IdGenerator> ids;

  BuildDeps() = default;
  template <class D>
  BuildDeps(const D& d)  // NOLINT(google-explicit-constructor)
      : workspaces(d.workspaces),
        tides(d.tides),
        variants(d.variants),
        builds(d.builds),
        artifacts(d.artifacts),
        buildTrigger(d.buildTrigger),
        clock(d.clock),
        ids(d.ids) {}
};

/**
 * `BuildDeps & SignalQueueDeps`. `buildsSerial` is the `serialByKey(deps.builds, …)` scope,
 * `signalsSerial` the outbox's.
 */
struct BuildEventDeps {
  std::shared_ptr<RecordStore<project_workspaces::ProjectWorkspace>> workspaces;
  std::shared_ptr<RecordStore<evolution_streams::Tide>> tides;
  std::shared_ptr<RecordStore<evolution_streams::Variant>> variants;
  std::shared_ptr<RecordStore<Build>> builds;
  std::shared_ptr<RecordStore<Artifact>> artifacts;
  std::shared_ptr<RecordStore<cc_management_feed::OutboxEntry>> signals;
  std::shared_ptr<BuildTriggerGateway> buildTrigger;
  std::shared_ptr<Clock> clock;
  std::shared_ptr<IdGenerator> ids;
  std::shared_ptr<KeyedSerializer> buildsSerial;
  std::shared_ptr<KeyedSerializer> signalsSerial;

  BuildEventDeps() = default;
  template <class D>
  BuildEventDeps(const D& d)  // NOLINT(google-explicit-constructor)
      : workspaces(d.workspaces),
        tides(d.tides),
        variants(d.variants),
        builds(d.builds),
        artifacts(d.artifacts),
        signals(d.signals),
        buildTrigger(d.buildTrigger),
        clock(d.clock),
        ids(d.ids),
        buildsSerial(d.buildsSerial),
        signalsSerial(d.signalsSerial) {}
};

struct FlowBuildInput {
  std::string projectCode;
  std::string variantId;
  std::string commit;
  BuildOrigin origin = BuildOrigin::VariantMainlineUpdated;
};

/** A Cf Flow trigger (e.g. variant mainline updated) asks Cc to build the target commit once. */
Result<Build> requestFlowBuild(const BuildDeps& deps, const FlowBuildInput& input);

struct RetryBuildInput {
  std::string projectCode;
  std::string buildId;
};

/** Explicit human rerun after reading the failure log. */
Result<Build> retryBuild(const BuildDeps& deps, const RetryBuildInput& input);

/**
 * Applies a Cc build-hook event. Builds Cc started on its own (without a Cf request)
 * are recorded under the event's dedupe key the first time they are reported.
 */
Result<BuildEventEffect> ingestBuildEvent(const BuildEventDeps& deps, const BuildEvent& event);

}  // namespace conflux::playable_results
