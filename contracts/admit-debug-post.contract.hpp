#pragma once
#include "augur/contract_runtime.hpp"
#include "contracts/contract-support.hpp"
#include "play-feedback/domain/debug-intake.hpp"

/** C-5: debug posts are refused outside Cf Flow and bound to the claimed build. */
namespace contracts {
inline const auto admit_debug_post_checks = augur::post_only(
    [](const conflux::Result<conflux::play_feedback::AdmittedDebugPost>& result,
       const conflux::play_feedback::DebugPostInput& input) -> augur::Verdict {
      if (!input.intakeOpen) return support::holds(!result.ok(), "post admitted while intake closed");
      if (!result.ok()) return augur::pass();
      const auto& played = result.value().playedBuild;
      return support::holds(played.buildId == input.claim.buildId && played.commit == input.claim.commit, "build binding drifted");
    });
}  // namespace contracts
