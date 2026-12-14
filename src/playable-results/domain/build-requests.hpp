#pragma once
#include <cstdint>
#include <string>
#include <variant>
#include <vector>

#include "playable-results/domain/model.hpp"
#include "project-workspaces/domain/model.hpp"
#include "shared/external-outcome.hpp"
#include "evolution-streams/domain/flow-rules.hpp"
#include "shared/json.hpp"
#include "shared/result.hpp"

namespace conflux::playable_results {

struct BuildTarget {
  std::string projectCode;
  std::string tideId;
  std::string variantId;
  std::string commit;
};

std::string buildDedupeKey(const BuildTarget& target, BuildOrigin origin, std::int64_t attempt = 0);

/** `action: 'send'`. */
struct BuildRequestSend {
  Build build;
};
/** `action: 'existing'`. */
struct BuildRequestExisting {
  Build build;
};
using BuildRequestPlan = std::variant<BuildRequestSend, BuildRequestExisting>;

/** The build carried by either plan. */
const Build& buildOf(const BuildRequestPlan& plan);

/** `{ id, at }`: the same shape as evolution_streams::Stamp. */
using BuildStamp = evolution_streams::Stamp;

/**
 * Decides whether a flow trigger should start a build. Repeated hooks for the same
 * commit return the existing record, so a build is never restarted without bound.
 */
Result<BuildRequestPlan> planFlowBuild(const std::vector<Build>& existing, const project_workspaces::BuildSettings& settings,
                                       const BuildTarget& target, BuildOrigin origin, const BuildStamp& stamp);

/**
 * A rerun is an explicit human decision made after reading the failure; it is allowed only
 * when the latest attempt for that commit is known to have failed or was never delivered.
 */
Result<Build> planRetry(const std::vector<Build>& builds, const Build& failed, const BuildStamp& stamp);

/** Records what happened when Cf handed the request to the Cc build hook. */
template <class T>
Build applyBuildRequestOutcome(const Build& build, const ExternalOutcome<T>& outcome, const std::string& at) {
  Build next = build;
  next.updatedAt = at;
  if (const auto* rejected = std::get_if<Rejected>(&outcome)) {
    next.state = BuildState::Failed;
    next.failureSummary = "Cc がビルド要求を拒否: " + rejected->detail;
  } else if (const auto* notConnected = std::get_if<NotConnected>(&outcome)) {
    next.state = BuildState::NotConnected;
    next.failureSummary = notConnected->reason;
  } else if (const auto* unknown = std::get_if<UnknownOutcome>(&outcome)) {
    next.state = BuildState::Unknown;
    next.failureSummary = unknown->reason;
  }
  return next;
}

void to_json(Json& j, const BuildRequestPlan& v);

}  // namespace conflux::playable_results
