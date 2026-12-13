#include "adoption-decisions/domain/decision-history.hpp"

#include "shared/text.hpp"

namespace conflux::adoption_decisions {

const AdoptionDecision* EffectiveDecisions::get(const std::string& variantId) const {
  for (const auto& e : entries_) {
    if (e.first == variantId) return &e.second;
  }
  return nullptr;
}

void EffectiveDecisions::set(const std::string& variantId, const AdoptionDecision& decision) {
  for (auto& e : entries_) {
    if (e.first == variantId) {
      e.second = decision;
      return;
    }
  }
  entries_.emplace_back(variantId, decision);
}

EffectiveDecisions effectiveDecisions(const std::vector<AdoptionDecision>& decisions) {
  EffectiveDecisions effective;
  for (const auto& entry : decisions) {
    const AdoptionDecision* previous = effective.get(entry.variantId);
    if (previous == nullptr || (previous->automation && !entry.automation) ||
        (previous->automation.has_value() == entry.automation.has_value() && !utf16Less(entry.decidedAt, previous->decidedAt))) {
      effective.set(entry.variantId, entry);
    }
  }
  return effective;
}

}  // namespace conflux::adoption_decisions
