#pragma once
#include <string>
#include <variant>

#include "augur/contract_runtime.hpp"
#include "contracts/contract-support.hpp"
#include "evolution-streams/domain/tide-closure.hpp"

/** C-25: closing records reason, actor, origin and time once; a repeated close keeps the first record. */
namespace contracts {
inline const auto plan_tide_closure_checks = augur::post_only(
    [](const conflux::Result<conflux::evolution_streams::TideClosurePlan>& result, const conflux::evolution_streams::Tide& tide,
       const conflux::evolution_streams::TideClosureDraft&, const std::string& at) -> augur::Verdict {
      using namespace conflux::evolution_streams;
      if (!result.ok()) {
        return support::holds(result.error().code == "invalid_closure", "closure failed for a reason other than its input");
      }
      const Tide& closed = closedTideOf(result.value());
      if (closed.id != tide.id || closed.slug != tide.slug || closed.status != TideStatus::Closed) {
        return augur::fail("closure lost the tide or its closed status");
      }
      if (tide.status == TideStatus::Closed && tide.closure) {
        // JSON.stringify equality of the two closures.
        return support::holds(std::holds_alternative<TideAlreadyClosed>(result.value()) && closed.closure == tide.closure,
                              "a repeated close rewrote the first closure");
      }
      // `closed.closure.closedAt` throws in TypeScript when the closure is missing; .value() does the same here.
      return support::holds(std::holds_alternative<TideClosed>(result.value()) && closed.closure.value().closedAt == at &&
                                !closed.closure.value().reason.empty(),
                            "first close did not record its reason and time");
    });
}  // namespace contracts
