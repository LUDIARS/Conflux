#pragma once
/**
 * Everything the delivery surface needs; assembled once in the composition root (composeDeps).
 *
 * TS `AppDeps` is the intersection of every use case's Deps type. Here it is one aggregate whose
 * members carry the same names, so it converts implicitly to each narrow Deps struct
 * (`createTide(deps, …)` reads as in TS). Stores, gateways, clock and ids are shared pointers, so a
 * copy with one member replaced (`{ ...deps, managementEvents: gateway }`) shares everything else.
 *
 * `*Serial` members replace `serialByKey(scope, …)`: TS keyed its queues by the store object
 * (`deps.workspaces`, `deps.builds`, `deps.signals`, `deps.playtestResults`); one KeyedSerializer per
 * such scope is created by composeDeps and shared by every copy of the AppDeps.
 */
#include <memory>
#include <optional>
#include <string>

#include "adapters/config/load-config.hpp"
#include "adoption-decisions/domain/model.hpp"
#include "cc-management-feed/domain/model.hpp"
#include "cc-management-feed/ports.hpp"
#include "evolution-streams/domain/model.hpp"
#include "flow-isolation/domain/selection-record.hpp"
#include "flow-isolation/ports.hpp"
#include "implementation-requests/domain/model.hpp"
#include "implementation-requests/ports.hpp"
#include "play-feedback/domain/model.hpp"
#include "playable-results/domain/model.hpp"
#include "playable-results/domain/playtest-result.hpp"
#include "playable-results/ports.hpp"
#include "project-workspaces/domain/model.hpp"
#include "project-workspaces/ports.hpp"
#include "shared/record-store.hpp"
#include "shared/runtime.hpp"
#include "shared/serial-by-key.hpp"

namespace conflux::adapters::http {

struct AppDeps {
  // Stores (src/adapters/compose: one collection each).
  std::shared_ptr<RecordStore<project_workspaces::ProjectWorkspace>> workspaces;
  std::shared_ptr<RecordStore<evolution_streams::Tide>> tides;
  std::shared_ptr<RecordStore<evolution_streams::Variant>> variants;
  std::shared_ptr<RecordStore<evolution_streams::Revision>> revisions;
  std::shared_ptr<RecordStore<play_feedback::Comment>> comments;
  std::shared_ptr<RecordStore<play_feedback::Rating>> ratings;
  std::shared_ptr<RecordStore<adoption_decisions::AdoptionDecision>> decisions;
  std::shared_ptr<RecordStore<implementation_requests::ImplementationRequest>> requests;
  std::shared_ptr<RecordStore<flow_isolation::SelectionRecord>> selections;
  std::shared_ptr<RecordStore<playable_results::Build>> builds;
  std::shared_ptr<RecordStore<playable_results::Artifact>> artifacts;
  std::shared_ptr<RecordStore<playable_results::PlaytestResult>> playtestResults;
  std::shared_ptr<RecordStore<playable_results::Deployment>> deployments;
  std::shared_ptr<RecordStore<cc_management_feed::OutboxEntry>> signals;

  // Gateways.
  std::shared_ptr<project_workspaces::CcProjectRegistry> registry;
  std::shared_ptr<flow_isolation::CcHarnessGateway> harness;
  std::shared_ptr<implementation_requests::CcSpawnGateway> spawner;
  std::shared_ptr<playable_results::BuildTriggerGateway> buildTrigger;
  std::shared_ptr<playable_results::CcIdentityGateway> identity;
  std::shared_ptr<playable_results::DeployGateway> deployTarget;
  std::shared_ptr<cc_management_feed::CcManagementEventsGateway> managementEvents;

  std::shared_ptr<Clock> clock;
  std::shared_ptr<IdGenerator> ids;
  /** Shared secret the Cc hooks present. When absent, see `mode`. */
  std::optional<std::string> hookToken;
  /** `org`: no token disables hook intake (503). `solo`: no token admits loopback callers without credentials. */
  config::ConfluxMode mode = config::ConfluxMode::Org;

  // serialByKey scopes.
  std::shared_ptr<KeyedSerializer> workspacesSerial;
  std::shared_ptr<KeyedSerializer> buildsSerial;
  std::shared_ptr<KeyedSerializer> playtestResultsSerial;
  std::shared_ptr<KeyedSerializer> signalsSerial;
};

}  // namespace conflux::adapters::http
