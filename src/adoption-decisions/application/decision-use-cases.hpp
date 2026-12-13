#pragma once
#include <memory>
#include <string>

#include "adoption-decisions/domain/decision-rules.hpp"
#include "adoption-decisions/domain/model.hpp"
#include "cc-management-feed/domain/model.hpp"
#include "evolution-streams/domain/model.hpp"
#include "playable-results/domain/model.hpp"
#include "project-workspaces/domain/model.hpp"
#include "shared/record-store.hpp"
#include "shared/result.hpp"
#include "shared/runtime.hpp"
#include "shared/serial-by-key.hpp"

namespace conflux::adoption_decisions {

/** `workspacesSerial` is the `serialByKey(deps.workspaces, …)` scope. */
struct DecisionDeps {
  std::shared_ptr<RecordStore<project_workspaces::ProjectWorkspace>> workspaces;
  std::shared_ptr<RecordStore<evolution_streams::Variant>> variants;
  std::shared_ptr<RecordStore<playable_results::Build>> builds;
  std::shared_ptr<RecordStore<playable_results::Artifact>> artifacts;
  std::shared_ptr<RecordStore<AdoptionDecision>> decisions;
  std::shared_ptr<Clock> clock;
  std::shared_ptr<IdGenerator> ids;
  std::shared_ptr<KeyedSerializer> workspacesSerial;

  DecisionDeps() = default;
  template <class D>
  DecisionDeps(const D& d)  // NOLINT(google-explicit-constructor)
      : workspaces(d.workspaces),
        variants(d.variants),
        builds(d.builds),
        artifacts(d.artifacts),
        decisions(d.decisions),
        clock(d.clock),
        ids(d.ids),
        workspacesSerial(d.workspacesSerial) {}
};

/** `DecisionDeps & SignalQueueDeps`. */
struct DecisionSignalDeps {
  std::shared_ptr<RecordStore<project_workspaces::ProjectWorkspace>> workspaces;
  std::shared_ptr<RecordStore<evolution_streams::Variant>> variants;
  std::shared_ptr<RecordStore<playable_results::Build>> builds;
  std::shared_ptr<RecordStore<playable_results::Artifact>> artifacts;
  std::shared_ptr<RecordStore<AdoptionDecision>> decisions;
  std::shared_ptr<RecordStore<cc_management_feed::OutboxEntry>> signals;
  std::shared_ptr<Clock> clock;
  std::shared_ptr<IdGenerator> ids;
  std::shared_ptr<KeyedSerializer> workspacesSerial;
  std::shared_ptr<KeyedSerializer> signalsSerial;

  DecisionSignalDeps() = default;
  template <class D>
  DecisionSignalDeps(const D& d)  // NOLINT(google-explicit-constructor)
      : workspaces(d.workspaces),
        variants(d.variants),
        builds(d.builds),
        artifacts(d.artifacts),
        decisions(d.decisions),
        signals(d.signals),
        clock(d.clock),
        ids(d.ids),
        workspacesSerial(d.workspacesSerial),
        signalsSerial(d.signalsSerial) {}
};

Result<AdoptionDecision> decideAdoption(const DecisionSignalDeps& deps, const DecisionDraft& draft);

/** `IntegrationReport & { projectCode }`. */
struct IntegrationInput : IntegrationReport {
  std::string projectCode;
};

/** Receives the integration fact from Cc/Rv/GitHub (via the Cc hook route). */
Result<AdoptionDecision> recordIntegration(const DecisionDeps& deps, const IntegrationInput& input);

}  // namespace conflux::adoption_decisions
