#pragma once
#include <memory>
#include <optional>
#include <string>

#include "adoption-decisions/domain/model.hpp"
#include "cc-management-feed/domain/model.hpp"
#include "evolution-streams/domain/model.hpp"
#include "play-feedback/domain/model.hpp"
#include "playable-results/domain/model.hpp"
#include "playable-results/domain/playtest-result.hpp"
#include "project-workspaces/domain/model.hpp"
#include "shared/json.hpp"
#include "shared/record-store.hpp"
#include "shared/result.hpp"
#include "shared/runtime.hpp"
#include "shared/serial-by-key.hpp"

namespace conflux::adoption_decisions {

/** `DecisionDeps & SignalQueueDeps & { revisions, ratings, playtestResults }`. */
struct AutoEvaluationDeps {
  std::shared_ptr<RecordStore<project_workspaces::ProjectWorkspace>> workspaces;
  std::shared_ptr<RecordStore<evolution_streams::Variant>> variants;
  std::shared_ptr<RecordStore<evolution_streams::Revision>> revisions;
  std::shared_ptr<RecordStore<playable_results::Build>> builds;
  std::shared_ptr<RecordStore<playable_results::Artifact>> artifacts;
  std::shared_ptr<RecordStore<playable_results::PlaytestResult>> playtestResults;
  std::shared_ptr<RecordStore<play_feedback::Rating>> ratings;
  std::shared_ptr<RecordStore<AdoptionDecision>> decisions;
  std::shared_ptr<RecordStore<cc_management_feed::OutboxEntry>> signals;
  std::shared_ptr<Clock> clock;
  std::shared_ptr<IdGenerator> ids;
  std::shared_ptr<KeyedSerializer> workspacesSerial;
  std::shared_ptr<KeyedSerializer> signalsSerial;

  AutoEvaluationDeps() = default;
  template <class D>
  AutoEvaluationDeps(const D& d)  // NOLINT(google-explicit-constructor)
      : workspaces(d.workspaces),
        variants(d.variants),
        revisions(d.revisions),
        builds(d.builds),
        artifacts(d.artifacts),
        playtestResults(d.playtestResults),
        ratings(d.ratings),
        decisions(d.decisions),
        signals(d.signals),
        clock(d.clock),
        ids(d.ids),
        workspacesSerial(d.workspacesSerial),
        signalsSerial(d.signalsSerial) {}
};

enum class EvaluationKind { Manual, Automatic, Disabled };

}  // namespace conflux::adoption_decisions

CONFLUX_ENUM_STRINGS(conflux::adoption_decisions::EvaluationKind,
                     {conflux::adoption_decisions::EvaluationKind::Manual, "manual"},
                     {conflux::adoption_decisions::EvaluationKind::Automatic, "automatic"},
                     {conflux::adoption_decisions::EvaluationKind::Disabled, "disabled"})

namespace conflux::adoption_decisions {

/** `{ kind: 'manual' | 'automatic', decision } | { kind: 'disabled' }`: `decision` is set exactly when kind is not Disabled. */
struct Evaluation {
  EvaluationKind kind = EvaluationKind::Disabled;
  std::optional<AdoptionDecision> decision;
};

Result<Evaluation> evaluateVariant(const AutoEvaluationDeps& deps, const std::string& projectCode, const std::string& variantId);

void to_json(Json& j, const Evaluation& v);

}  // namespace conflux::adoption_decisions
