#pragma once
#include <cstdint>
#include <set>
#include <string>
#include <vector>

#include "adoption-decisions/domain/top-rated.hpp"
#include "augur/contract_runtime.hpp"
#include "contracts/contract-support.hpp"

/** C-27: only variants with valid ratings of their target version, at or above the threshold, within the limit, best first. */
namespace contracts {
inline const auto rank_top_rated_checks = augur::post_only(
    [](const std::vector<conflux::adoption_decisions::TopRatedVariant>& ranked,
       const conflux::adoption_decisions::TopRatedInput& input) -> augur::Verdict {
      if (static_cast<std::int64_t>(ranked.size()) > input.query.limit) return augur::fail("more variants than the limit");
      for (const auto& entry : ranked) {
        const double score = entry.averageScore;
        if (entry.ratingCount < 1 || score < input.query.minScore || score > 1 || score < 0) {
          return augur::fail("listed a variant without valid ratings or below the threshold");
        }
      }
      for (std::size_t i = 1; i < ranked.size(); ++i) {
        if (ranked[i].averageScore > ranked[i - 1].averageScore) return augur::fail("not sorted by average score");
      }
      std::set<std::string> ids;
      for (const auto& entry : ranked) ids.insert(entry.variantId);
      return support::holds(ids.size() == ranked.size(), "a variant was listed twice");
    });
}  // namespace contracts
