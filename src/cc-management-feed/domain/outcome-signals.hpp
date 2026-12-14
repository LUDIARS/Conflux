#pragma once
#include <optional>

#include "adoption-decisions/domain/model.hpp"
#include "cc-management-feed/domain/model.hpp"
#include "evolution-streams/domain/model.hpp"
#include "playable-results/domain/model.hpp"
#include "playable-results/domain/playtest-result.hpp"

namespace conflux::cc_management_feed {

ManagementSignal adoptionSignal(const adoption_decisions::AdoptionDecision& decision);

/** Only terminal builds (succeeded / failed) are reported; others yield nullopt. */
std::optional<ManagementSignal> buildSignal(const playable_results::Build& build);

ManagementSignal playtestSignal(const playable_results::PlaytestResult& result);

/**
 * A tide judged to have no prospect; Cc learns which flow stopped and why (CF-TIDE-CLOSE-001).
 * `tide.closure` must be present (`Tide & { closure: TideClosure }`); std::logic_error otherwise.
 */
ManagementSignal tideClosedSignal(const evolution_streams::Tide& tide);

}  // namespace conflux::cc_management_feed
