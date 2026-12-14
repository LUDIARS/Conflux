#pragma once
#include <string>

#include "augur/contract_runtime.hpp"
#include "cc-management-feed/domain/outcome-signals.hpp"
#include "contracts/contract-support.hpp"
#include "shared/text.hpp"

/** C-26: a tide-closed signal keeps the tide's id, target, closing actor and time, and names the tide. */
namespace contracts {
inline const auto tide_closed_signal_checks = augur::post_only(
    [](const conflux::cc_management_feed::ManagementSignal& signal, const conflux::evolution_streams::Tide& tide) -> augur::Verdict {
      using namespace conflux::cc_management_feed;
      // `tide.closure.origin` throws in TypeScript when the closure is missing; .value() does the same here.
      const auto& closure = tide.closure.value();
      const std::string title = conflux::utf16Prefix(conflux::jsTrim(conflux::collapseJsWhitespace(tide.title)), 64);
      return support::holds(signal.eventKey == "cf:tide-closed:" + tide.id && signal.kind == SignalKind::TideClosed &&
                                signal.projectCode == tide.projectCode && signal.targetKey == "tide/" + tide.id &&
                                signal.origin == closure.origin && signal.observedAt == closure.closedAt &&
                                signal.summary.find(title) != std::string::npos && conflux::utf16Length(signal.summary) <= 2000,
                            "tide-closed signal lost its closure context");
    });
}  // namespace contracts
