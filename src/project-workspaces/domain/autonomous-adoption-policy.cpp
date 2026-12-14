#include "project-workspaces/domain/autonomous-adoption-policy.hpp"

#include <array>
#include <cmath>
#include <string_view>

#include "shared/js-number.hpp"

namespace conflux::project_workspaces {

namespace {

constexpr std::array<std::string_view, 7> KEYS{"enabled",        "maxActiveVariants", "minPlaytests",  "minRatings",
                                               "minRatingScore", "maxCriticalBugs",   "maxFailureRate"};

/** `input.key === undefined ? fallback : input.key`. */
Json member(const Json& input, const char* key, Json fallback) {
  auto it = input.find(key);
  return it == input.end() ? fallback : *it;
}

bool isCount(const Json& value, double minimum) {
  if (!value.is_number()) return false;
  const double v = value.get<double>();
  return jsIsSafeInteger(v) && v >= minimum;
}

bool isRatio(const Json& value) {
  if (!value.is_number()) return false;
  const double v = value.get<double>();
  return v >= 0 && v <= 1;
}

}  // namespace

Result<AutonomousAdoptionPolicy> parseAutonomousAdoptionPolicy(const Json& input) {
  const auto& d = DEFAULT_AUTONOMOUS_ADOPTION;
  const Json enabled = member(input, "enabled", d.enabled);
  const Json maxActiveVariants = member(input, "maxActiveVariants", d.maxActiveVariants);
  const Json minPlaytests = member(input, "minPlaytests", d.minPlaytests);
  const Json minRatings = member(input, "minRatings", d.minRatings);
  const Json minRatingScore = member(input, "minRatingScore", jsonNumber(d.minRatingScore));
  const Json maxCriticalBugs = member(input, "maxCriticalBugs", d.maxCriticalBugs);
  const Json maxFailureRate = member(input, "maxFailureRate", jsonNumber(d.maxFailureRate));
  bool unknownKey = false;
  if (input.is_object()) {
    for (auto it = input.begin(); it != input.end(); ++it) {
      bool known = false;
      for (auto k : KEYS) known = known || it.key() == k;
      unknownKey = unknownKey || !known;
    }
  }
  if (!enabled.is_boolean() || !isCount(maxActiveVariants, 1) || !isCount(minPlaytests, 1) || !isCount(minRatings, 1) ||
      !isCount(maxCriticalBugs, 0) || !isRatio(minRatingScore) || !isRatio(maxFailureRate) || unknownKey) {
    return fail("invalid_autonomous_adoption_policy", "有効フラグ、件数、0〜1 のしきい値を確認してください");
  }
  return AutonomousAdoptionPolicy{
      enabled.get<bool>(),
      static_cast<std::int64_t>(maxActiveVariants.get<double>()),
      static_cast<std::int64_t>(minPlaytests.get<double>()),
      static_cast<std::int64_t>(minRatings.get<double>()),
      minRatingScore.get<double>(),
      static_cast<std::int64_t>(maxCriticalBugs.get<double>()),
      maxFailureRate.get<double>(),
  };
}

void to_json(Json& j, const AutonomousAdoptionPolicy& v) {
  j = Json::object();
  j["enabled"] = v.enabled;
  j["maxActiveVariants"] = v.maxActiveVariants;
  j["minPlaytests"] = v.minPlaytests;
  j["minRatings"] = v.minRatings;
  j["minRatingScore"] = jsonNumber(v.minRatingScore);
  j["maxCriticalBugs"] = v.maxCriticalBugs;
  j["maxFailureRate"] = jsonNumber(v.maxFailureRate);
}
void from_json(const Json& j, AutonomousAdoptionPolicy& v) {
  getReq(j, "enabled", v.enabled);
  getReq(j, "maxActiveVariants", v.maxActiveVariants);
  getReq(j, "minPlaytests", v.minPlaytests);
  getReq(j, "minRatings", v.minRatings);
  getReq(j, "minRatingScore", v.minRatingScore);
  getReq(j, "maxCriticalBugs", v.maxCriticalBugs);
  getReq(j, "maxFailureRate", v.maxFailureRate);
}

}  // namespace conflux::project_workspaces
