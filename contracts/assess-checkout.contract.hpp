#pragma once
#include "augur/contract_runtime.hpp"
#include "contracts/contract-support.hpp"
#include "flow-isolation/domain/selection.hpp"

/** C-14: uncommitted changes are never carried into another branch. */
namespace contracts {
inline const auto assess_checkout_checks = augur::post_only(
    [](const conflux::flow_isolation::CheckoutAssessment& result, const conflux::evolution_streams::BranchNamingPolicy&,
       const conflux::flow_isolation::FlowSelection&, const conflux::flow_isolation::Checkout& checkout) -> augur::Verdict {
      return support::holds(!checkout.dirty || !result.canSwitch, "dirty tree switch allowed");
    });
}  // namespace contracts
