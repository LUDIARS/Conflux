#pragma once
#include <variant>
#include <vector>

#include "augur/contract_runtime.hpp"
#include "contracts/contract-support.hpp"
#include "playable-results/domain/build-requests.hpp"

/** C-12: a repeated trigger for the same build identity returns the existing record. */
namespace contracts {
inline const auto plan_flow_build_checks = augur::post_only(
    [](const conflux::Result<conflux::playable_results::BuildRequestPlan>& result,
       const std::vector<conflux::playable_results::Build>& existing, const conflux::project_workspaces::BuildSettings&,
       const conflux::playable_results::BuildTarget&, const conflux::playable_results::BuildOrigin&,
       const conflux::playable_results::BuildStamp&) -> augur::Verdict {
      using conflux::playable_results::BuildRequestSend;
      if (!result.ok()) return augur::pass();
      const auto* send = std::get_if<BuildRequestSend>(&result.value());
      if (send == nullptr) return augur::pass();
      const auto& key = send->build.dedupeKey;
      bool duplicate = false;
      for (const auto& b : existing) duplicate = duplicate || b.dedupeKey == key;
      return support::holds(!duplicate, "duplicate build sent");
    });
}  // namespace contracts
