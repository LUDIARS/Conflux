#pragma once
#include <string>
#include <variant>

#include "evolution-streams/domain/model.hpp"
#include "playable-results/application/build-use-cases.hpp"
#include "playable-results/domain/model.hpp"
#include "shared/json.hpp"
#include "shared/result.hpp"

namespace conflux::playable_results {

/** `kind: 'requested'`. */
struct TriggerRequested {
  Build build;
};
/** `kind: 'skipped'`. */
struct TriggerSkipped {
  std::string reason;
};
using TriggerDecision = std::variant<TriggerRequested, TriggerSkipped>;

/**
 * Flow-linked build trigger (CF-BUILD-001): a revision recorded on the variant's mainline
 * with a commit asks Cc to build that commit, when the project configured this trigger.
 */
Result<TriggerDecision> onRevisionRecorded(const BuildDeps& deps, const evolution_streams::Revision& revision);

void to_json(Json& j, const TriggerRequested& v);
void to_json(Json& j, const TriggerSkipped& v);
void to_json(Json& j, const TriggerDecision& v);

}  // namespace conflux::playable_results
