#pragma once
#include <functional>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include "playable-results/domain/model.hpp"
#include "shared/json.hpp"
#include "shared/result.hpp"

namespace conflux::playable_results {

struct ReportedArtifact {
  std::string platform;
  ArtifactDelivery delivery = ArtifactDelivery::Download;
  std::string uri;
  std::optional<std::string> sha256;
  std::optional<double> sizeBytes;
};

/** Event posted by the Cc build hook to `POST /api/hooks/build-events`. */
struct BuildEvent {
  std::string dedupeKey;
  std::string projectCode;
  std::string variantId;
  std::string commit;
  /** A JS number; applyBuildEvent requires an integer >= 1. */
  double seq = 0;
  /** 'running' | 'succeeded' | 'failed'. */
  BuildState state = BuildState::Running;
  std::optional<std::string> logUri;
  std::optional<std::string> failureSummary;
  std::optional<std::vector<ReportedArtifact>> artifacts;
};

/** `kind: 'ignored'`. */
struct BuildEventIgnored {
  std::string reason;
  Build build;
};
/** `kind: 'applied'`. */
struct BuildEventApplied {
  Build build;
  std::vector<Artifact> artifacts;
};
using BuildEventEffect = std::variant<BuildEventIgnored, BuildEventApplied>;

/**
 * Applies one hook event. Duplicates and out-of-order events (seq not above the applied one)
 * are ignored, terminal states never regress, and the event must describe the same
 * project/variant/commit as the build it claims to update.
 */
Result<BuildEventEffect> applyBuildEvent(const Build& build, const BuildEvent& event, const std::function<std::string()>& newArtifactId,
                                         const std::string& at);

void to_json(Json& j, const BuildEventEffect& v);

}  // namespace conflux::playable_results
