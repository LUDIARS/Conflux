#pragma once
#include <string>

#include "augur/contract_runtime.hpp"
#include "cc-management-feed/domain/outcome-signals.hpp"
#include "contracts/contract-support.hpp"
#include "shared/text.hpp"

/** C-19: an adoption signal keeps the saved decision's id, target, actor and time. */
namespace contracts {
inline const auto adoption_signal_checks = augur::post_only(
    [](const conflux::cc_management_feed::ManagementSignal& signal,
       const conflux::adoption_decisions::AdoptionDecision& decision) -> augur::Verdict {
      using namespace conflux::cc_management_feed;
      const std::string head = std::string(conflux::toString(decision.verdict)) + " " +
                               conflux::utf16Prefix(conflux::collapseJsWhitespace(decision.reason), 64);
      return support::holds(signal.eventKey == "cf:adoption:" + decision.id && signal.kind == SignalKind::Adoption &&
                                signal.projectCode == decision.projectCode && signal.targetKey == "variant/" + decision.variantId &&
                                signal.origin == decision.origin.value_or(SignalOrigin::Human) &&
                                signal.observedAt == decision.decidedAt && support::startsWith(signal.summary, head) &&
                                conflux::utf16Length(signal.summary) <= 2000,
                            "adoption signal lost its saved decision context");
    });
}  // namespace contracts
