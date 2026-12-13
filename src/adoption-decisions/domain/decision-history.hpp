#pragma once
#include <string>
#include <utility>
#include <vector>

#include "adoption-decisions/domain/model.hpp"

namespace conflux::adoption_decisions {

/** `ReadonlyMap<variantId, AdoptionDecision>` in first-seen order. */
class EffectiveDecisions {
 public:
  using Entry = std::pair<std::string, AdoptionDecision>;
  const AdoptionDecision* get(const std::string& variantId) const;
  void set(const std::string& variantId, const AdoptionDecision& decision);
  std::size_t size() const noexcept { return entries_.size(); }
  std::vector<Entry>::const_iterator begin() const noexcept { return entries_.begin(); }
  std::vector<Entry>::const_iterator end() const noexcept { return entries_.end(); }

 private:
  std::vector<Entry> entries_;
};

/**
 * The decision in force per variant. A manual decision outranks automatic ones; among the same
 * kind the latest wins. Manual decisions include historical records written before origin was stored.
 */
EffectiveDecisions effectiveDecisions(const std::vector<AdoptionDecision>& decisions);

}  // namespace conflux::adoption_decisions
