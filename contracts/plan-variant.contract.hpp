#pragma once
#include "augur/contract_runtime.hpp"
#include "contracts/contract-support.hpp"
#include "evolution-streams/domain/flow-rules.hpp"

/** C-1: a duplicate variant slug within the same tide is never accepted. */
namespace contracts {
inline const auto plan_variant_checks = augur::post_only(
    [](const conflux::Result<conflux::evolution_streams::Variant>& result, const std::vector<conflux::evolution_streams::Tide>&,
       const std::vector<conflux::evolution_streams::Variant>& variants, const conflux::evolution_streams::VariantDraft& draft,
       const conflux::evolution_streams::Stamp&) -> augur::Verdict {
      bool duplicate = false;
      for (const auto& v : variants) duplicate = duplicate || (v.tideId == draft.tideId && v.slug == draft.slug);
      return support::holds(!duplicate || !result.ok(), "duplicate variant accepted");
    });
}  // namespace contracts
