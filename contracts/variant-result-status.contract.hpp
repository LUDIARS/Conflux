#pragma once
#include <optional>
#include <string>

#include "augur/contract_runtime.hpp"
#include "playable-results/domain/result-status.hpp"

/** C-11: "playable" and "is target" are only claimed for the target commit. */
namespace contracts {
inline const auto variant_result_status_checks = augur::post_only(
    [](const conflux::playable_results::VariantResultStatus& status,
       const conflux::playable_results::VariantResultInput& input) -> augur::Verdict {
      using conflux::playable_results::TargetResultState;
      const std::optional<std::string> targetBuildCommit =
          status.targetBuild ? std::optional<std::string>(status.targetBuild->commit) : std::nullopt;
      if (status.target == TargetResultState::Playable && targetBuildCommit != input.targetCommit) {
        return augur::fail("playable claimed for another commit");
      }
      if (status.lastPlayable && status.lastPlayable->isTarget &&
          std::optional<std::string>(status.lastPlayable->build.commit) != input.targetCommit) {
        return augur::fail("past build labelled target");
      }
      return augur::pass();
    });
}  // namespace contracts
