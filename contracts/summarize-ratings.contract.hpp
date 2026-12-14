#pragma once
#include <optional>
#include <string>
#include <vector>

#include "augur/contract_runtime.hpp"
#include "contracts/contract-support.hpp"
#include "play-feedback/domain/rating-rules.hpp"

/** C-6: only the current target build is labelled current. */
namespace contracts {
inline const auto summarize_ratings_checks = augur::post_only(
    [](const std::vector<conflux::play_feedback::BuildRatingSummary>& summaries, const std::vector<conflux::play_feedback::Rating>&,
       const std::optional<std::string>& currentBuildId) -> augur::Verdict {
      bool ok = true;
      for (const auto& s : summaries) ok = ok && (!s.isCurrent || std::optional<std::string>(s.buildId) == currentBuildId);
      return support::holds(ok, "past build labelled current");
    });
}  // namespace contracts
