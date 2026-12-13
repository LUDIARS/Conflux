#pragma once
#include <cstdint>

#include "shared/json.hpp"
#include "shared/result.hpp"

namespace conflux::project_workspaces {

struct AutonomousAdoptionPolicy {
  bool enabled = false;
  std::int64_t maxActiveVariants = 0;
  std::int64_t minPlaytests = 0;
  std::int64_t minRatings = 0;
  double minRatingScore = 0;
  std::int64_t maxCriticalBugs = 0;
  double maxFailureRate = 0;
  bool operator==(const AutonomousAdoptionPolicy&) const = default;
};

inline constexpr AutonomousAdoptionPolicy DEFAULT_AUTONOMOUS_ADOPTION{false, 3, 3, 3, 0.75, 0, 0.20};

/**
 * Parses a request body object (`Record<string, unknown>`): absent members take the defaults,
 * unknown members and values of the wrong type or range are refused.
 */
Result<AutonomousAdoptionPolicy> parseAutonomousAdoptionPolicy(const Json& input);

void to_json(Json& j, const AutonomousAdoptionPolicy& v);
void from_json(const Json& j, AutonomousAdoptionPolicy& v);

}  // namespace conflux::project_workspaces
