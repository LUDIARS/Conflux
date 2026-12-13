#pragma once
#include <optional>
#include <string>

#include "augur/contract_runtime.hpp"
#include "cc-management-feed/domain/outcome-signals.hpp"
#include "contracts/contract-support.hpp"
#include "shared/text.hpp"

/** C-20: only terminal builds are reported, with the record's id, target, state, time and the system origin. */
namespace contracts {
inline const auto build_signal_checks = augur::post_only(
    [](const std::optional<conflux::cc_management_feed::ManagementSignal>& signal,
       const conflux::playable_results::Build& build) -> augur::Verdict {
      using namespace conflux::cc_management_feed;
      using conflux::playable_results::BuildState;
      if (build.state != BuildState::Succeeded && build.state != BuildState::Failed) {
        return support::holds(!signal.has_value(), "non-terminal build produced a result signal");
      }
      return support::holds(signal.has_value() && signal->eventKey == "cf:build:" + build.id && signal->kind == SignalKind::Build &&
                                signal->projectCode == build.projectCode && signal->targetKey == "variant/" + build.variantId &&
                                signal->origin == SignalOrigin::System && signal->observedAt == build.updatedAt &&
                                support::startsWith(signal->summary, std::string(conflux::toString(build.state)) + " ") &&
                                conflux::utf16Length(signal->summary) <= 2000,
                            "build signal lost its saved outcome context");
    });
}  // namespace contracts
