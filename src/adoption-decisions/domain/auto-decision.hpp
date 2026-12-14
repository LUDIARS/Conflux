#pragma once
#include <string>

#include "adoption-decisions/domain/adoption-evidence.hpp"
#include "adoption-decisions/domain/auto-adoption-rules.hpp"
#include "adoption-decisions/domain/model.hpp"
#include "evolution-streams/domain/flow-rules.hpp"
#include "evolution-streams/domain/model.hpp"
#include "shared/result.hpp"

namespace conflux::adoption_decisions {

/** `decidedBy` of every automatic decision. */
inline constexpr const char* AUTOMATIC_ACTOR = "Conflux autonomous adoption";

Result<AdoptionDecision> planAutoDecision(const evolution_streams::Variant& variant, const AdoptionEvidence& evidence,
                                          const Assessment& assessment, const std::string& fingerprint,
                                          const evolution_streams::Stamp& stamp);

}  // namespace conflux::adoption_decisions
