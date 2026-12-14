#pragma once
#include <optional>
#include <string>
#include <vector>

#include "playable-results/domain/model.hpp"
#include "shared/json.hpp"

namespace conflux::playable_results {

enum class TargetResultState {
  NoTarget,
  NotBuilt,
  Requested,
  Running,
  Failed,
  Unknown,
  NotConnected,
  SucceededWithoutArtifact,
  Playable,
};

}  // namespace conflux::playable_results

CONFLUX_ENUM_STRINGS(conflux::playable_results::TargetResultState,
                     {conflux::playable_results::TargetResultState::NoTarget, "no_target"},
                     {conflux::playable_results::TargetResultState::NotBuilt, "not_built"},
                     {conflux::playable_results::TargetResultState::Requested, "requested"},
                     {conflux::playable_results::TargetResultState::Running, "running"},
                     {conflux::playable_results::TargetResultState::Failed, "failed"},
                     {conflux::playable_results::TargetResultState::Unknown, "unknown"},
                     {conflux::playable_results::TargetResultState::NotConnected, "not_connected"},
                     {conflux::playable_results::TargetResultState::SucceededWithoutArtifact, "succeeded_without_artifact"},
                     {conflux::playable_results::TargetResultState::Playable, "playable"})

namespace conflux::playable_results {

struct PlayableSnapshot {
  Build build;
  std::vector<Artifact> artifacts;
  /** False when this is an older build than the variant's target commit. */
  bool isTarget = false;
};

struct VariantResultStatus {
  std::optional<std::string> targetCommit;
  TargetResultState target = TargetResultState::NoTarget;
  std::optional<Build> targetBuild;
  std::vector<Artifact> targetArtifacts;
  /** Most recent build that did produce artifacts; may be a past version. */
  std::optional<PlayableSnapshot> lastPlayable;
};

struct VariantResultInput {
  std::string variantId;
  std::optional<std::string> targetCommit;
  std::vector<Build> builds;
  std::vector<Artifact> artifacts;
};

/**
 * Result status of one variant (CF-ARTIFACT-001). The target is the variant's latest
 * recorded commit; a failed target never borrows an older build's success, which is
 * reported separately as `lastPlayable` with `isTarget: false`.
 */
VariantResultStatus variantResultStatus(const VariantResultInput& input);

/** A tide/variant result counts as complete only when its target version is playable. */
bool isResultComplete(const VariantResultStatus& status);

std::string describeTargetState(TargetResultState state);

void to_json(Json& j, const PlayableSnapshot& v);
void to_json(Json& j, const VariantResultStatus& v);

}  // namespace conflux::playable_results
