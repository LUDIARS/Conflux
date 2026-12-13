#pragma once
#include <optional>
#include <string>

#include "play-feedback/domain/comment-rules.hpp"
#include "play-feedback/domain/model.hpp"
#include "shared/result.hpp"

namespace conflux::play_feedback {

/** What a game's debug screen claims about the build it is running. */
struct DebugBuildClaim {
  std::string projectCode;
  std::string variantId;
  std::string buildId;
  std::string commit;
};

struct DebugPostInput {
  bool intakeOpen = false;
  std::optional<VariantFacts> variant;
  std::optional<BuildFacts> build;
  DebugBuildClaim claim;
};

struct AdmittedDebugPost {
  VariantFacts variant;
  PlayedBuildRef playedBuild;
};

/**
 * Admits a debug-screen post (CF-DEBUG-001). Games outside Cf Flow are refused, and the
 * claimed build must be a Cf-recorded build of the same variant and commit, so a post from
 * an old build is never attributed to a newer one.
 */
Result<AdmittedDebugPost> admitDebugPost(const DebugPostInput& input);

}  // namespace conflux::play_feedback
