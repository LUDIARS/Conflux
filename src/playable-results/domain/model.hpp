#pragma once
#include <optional>
#include <string>
#include <vector>

#include "project-workspaces/domain/model.hpp"
#include "shared/js-key-order.hpp"
#include "shared/json.hpp"

namespace conflux::playable_results {

/**
 * Build lifecycle as reported by the Cc build hook (CF-BUILD-001).
 * `not_connected`: Cf asked but the Cc build route is not deployed/configured; nothing runs.
 * `unknown`: the request or a report was lost; reconcile before any rerun.
 */
enum class BuildState { Requested, Running, Succeeded, Failed, Unknown, NotConnected };

/** BuildTrigger | 'manual-retry' | 'hook-reported'. */
enum class BuildOrigin { VariantMainlineUpdated, WorkBranchSubmitted, ManualRetry, HookReported };

/**
 * 'download' | 'deployable'. `Unrecognized` (no spelling) stands for an unchecked value from a
 * hook body; applyBuildEvent refuses it as `invalid_artifact`.
 */
enum class ArtifactDelivery { Download, Deployable, Unrecognized };

enum class DeploymentState { Requested, Succeeded, Failed, Unknown, NotConnected };

}  // namespace conflux::playable_results

CONFLUX_ENUM_STRINGS(conflux::playable_results::BuildState,
                     {conflux::playable_results::BuildState::Requested, "requested"},
                     {conflux::playable_results::BuildState::Running, "running"},
                     {conflux::playable_results::BuildState::Succeeded, "succeeded"},
                     {conflux::playable_results::BuildState::Failed, "failed"},
                     {conflux::playable_results::BuildState::Unknown, "unknown"},
                     {conflux::playable_results::BuildState::NotConnected, "not_connected"})
CONFLUX_ENUM_STRINGS(conflux::playable_results::BuildOrigin,
                     {conflux::playable_results::BuildOrigin::VariantMainlineUpdated, "variant-mainline-updated"},
                     {conflux::playable_results::BuildOrigin::WorkBranchSubmitted, "work-branch-submitted"},
                     {conflux::playable_results::BuildOrigin::ManualRetry, "manual-retry"},
                     {conflux::playable_results::BuildOrigin::HookReported, "hook-reported"})
CONFLUX_ENUM_STRINGS(conflux::playable_results::ArtifactDelivery,
                     {conflux::playable_results::ArtifactDelivery::Download, "download"},
                     {conflux::playable_results::ArtifactDelivery::Deployable, "deployable"})
CONFLUX_ENUM_STRINGS(conflux::playable_results::DeploymentState,
                     {conflux::playable_results::DeploymentState::Requested, "requested"},
                     {conflux::playable_results::DeploymentState::Succeeded, "succeeded"},
                     {conflux::playable_results::DeploymentState::Failed, "failed"},
                     {conflux::playable_results::DeploymentState::Unknown, "unknown"},
                     {conflux::playable_results::DeploymentState::NotConnected, "not_connected"})

namespace conflux::playable_results {

/** The BuildOrigin spelled like a project's BuildTrigger, when it is one. */
std::optional<project_workspaces::BuildTrigger> triggerOf(BuildOrigin origin);
/** A project BuildTrigger as a BuildOrigin. */
BuildOrigin originOf(project_workspaces::BuildTrigger trigger);

struct Build {
  std::string id;
  std::string projectCode;
  std::string tideId;
  std::string variantId;
  std::string commit;
  BuildOrigin origin = BuildOrigin::HookReported;
  /** Identity of "the same build request"; duplicate hooks resolve to the same record. */
  std::string dedupeKey;
  std::optional<std::string> retryOf;
  BuildState state = BuildState::Requested;
  /** Highest hook event sequence applied; older/duplicate events are ignored. A JS number. */
  double eventSeq = 0;
  std::optional<std::string> logUri;
  std::optional<std::string> failureSummary;
  std::string requestedAt;
  std::string updatedAt;
  /** Stored property order (bookkeeping for JSON output; see shared/js-key-order.hpp). */
  JsKeyOrder keyOrder{};
  bool operator==(const Build&) const = default;
};

/** A playable output. Cf stores only the reference Cc reported, never the binary. */
struct Artifact {
  std::string id;
  std::string projectCode;
  std::string buildId;
  std::string tideId;
  std::string variantId;
  std::string commit;
  std::string platform;
  ArtifactDelivery delivery = ArtifactDelivery::Download;
  std::string uri;
  std::optional<std::string> sha256;
  /** As reported by the hook (a JS number). */
  std::optional<double> sizeBytes;
  std::string createdAt;
  bool operator==(const Artifact&) const = default;
};

struct Deployment {
  std::string id;
  std::string projectCode;
  std::string artifactId;
  std::string buildId;
  std::string variantId;
  std::string environment;
  std::string actorId;
  /** Roles Cc reported at the time of the check; kept for the audit trail. */
  std::vector<std::string> actorRoles;
  DeploymentState state = DeploymentState::Requested;
  std::optional<std::string> detail;
  std::string requestedAt;
  std::string updatedAt;
  /** Stored property order (bookkeeping for JSON output; see shared/js-key-order.hpp). */
  JsKeyOrder keyOrder{};
  bool operator==(const Deployment&) const = default;
};

void to_json(Json& j, const Build& v);
void from_json(const Json& j, Build& v);
void to_json(Json& j, const Artifact& v);
void from_json(const Json& j, Artifact& v);
void to_json(Json& j, const Deployment& v);
void from_json(const Json& j, Deployment& v);

}  // namespace conflux::playable_results
