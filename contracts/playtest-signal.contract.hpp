#pragma once
#include "augur/contract_runtime.hpp"
#include "cc-management-feed/domain/outcome-signals.hpp"
#include "contracts/contract-support.hpp"
#include "shared/text.hpp"

/** C-21: a playtest signal keeps the result's id, target, actor and time, and names the played build. */
namespace contracts {
inline const auto playtest_signal_checks = augur::post_only(
    [](const conflux::cc_management_feed::ManagementSignal& signal,
       const conflux::playable_results::PlaytestResult& result) -> augur::Verdict {
      using namespace conflux::cc_management_feed;
      return support::holds(signal.eventKey == "cf:playtest:" + result.id && signal.kind == SignalKind::Playtest &&
                                signal.projectCode == result.projectCode && signal.targetKey == "variant/" + result.variantId &&
                                signal.origin == result.origin && signal.observedAt == result.observedAt &&
                                support::startsWith(signal.summary, result.buildId + " ") &&
                                conflux::utf16Length(signal.summary) <= 2000,
                            "playtest signal lost its saved result context");
    });
}  // namespace contracts
