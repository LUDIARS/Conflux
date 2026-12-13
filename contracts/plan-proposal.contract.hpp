#pragma once
#include <variant>

#include "augur/contract_runtime.hpp"
#include "contracts/contract-support.hpp"
#include "evolution-streams/domain/proposal-rules.hpp"

/** C-22: a registered proposal reuses its variant, and nothing new is planned at capacity. */
namespace contracts {
inline const auto plan_proposal_checks = augur::post_only(
    [](const conflux::Result<conflux::evolution_streams::ProposalPlan>& result,
       const conflux::evolution_streams::ProposalInput& input) -> augur::Verdict {
      using namespace conflux::evolution_streams;
      const Variant* existing = nullptr;
      for (const auto& variant : input.variants) {
        if (variant.proposal && variant.proposal->id == input.draft.proposalId) {
          existing = &variant;
          break;
        }
      }
      if (existing != nullptr) {
        const auto* replay = result.ok() ? std::get_if<ExistingProposal>(&result.value()) : nullptr;
        return support::holds(replay != nullptr && replay->variant.id == existing->id, "retry did not return the original variant");
      }
      if (input.activeCount >= input.limit) {
        return support::holds(!result.ok() && result.error().code == "variant_capacity_reached", "a new proposal was planned at capacity");
      }
      if (!result.ok()) return augur::pass();
      const auto* created = std::get_if<CreatedProposal>(&result.value());
      return support::holds(created != nullptr && created->variant.proposal && created->variant.proposal->id == input.draft.proposalId &&
                                created->variant.tideId == created->tide.id,
                            "proposal and tide linkage lost");
    });
}  // namespace contracts
