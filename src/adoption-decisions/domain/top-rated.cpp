#include "adoption-decisions/domain/top-rated.hpp"

#include <algorithm>
#include <cmath>
#include <map>

#include "adoption-decisions/domain/adoption-evidence.hpp"
#include "adoption-decisions/domain/decision-history.hpp"
#include "evolution-streams/domain/flow-rules.hpp"
#include "playable-results/domain/result-status.hpp"
#include "shared/js-number.hpp"
#include "shared/text.hpp"
#include "augur/contract_runtime.hpp" /* augur-inject:import:d8f54a70 */
#include "../../../contracts/rank-top-rated.contract.hpp" /* augur-inject:contract-predicate:7b9f6f11 */

namespace conflux::adoption_decisions {

Result<TopRatedQuery> parseTopRatedQuery(const std::optional<std::string>& limit, const std::optional<std::string>& minScore) {
  const double parsedLimit = !limit || limit->empty() ? static_cast<double>(TOP_RATED_DEFAULT_LIMIT) : jsStringToNumber(*limit);
  const double parsedMin = !minScore || minScore->empty() ? TOP_RATED_DEFAULT_MIN_SCORE : jsStringToNumber(*minScore);
  if (!jsIsInteger(parsedLimit) || parsedLimit < 1 || parsedLimit > static_cast<double>(TOP_RATED_MAX_LIMIT)) {
    return fail("invalid_query", "limit は 1〜" + std::to_string(TOP_RATED_MAX_LIMIT) + " の整数で指定してください");
  }
  if (!std::isfinite(parsedMin) || parsedMin < 0 || parsedMin > 1) {
    return fail("invalid_query", "min_score は 0〜1 の数で指定してください");
  }
  return TopRatedQuery{static_cast<std::int64_t>(parsedLimit), parsedMin};
}

std::vector<TopRatedVariant> rankTopRatedVariants(const TopRatedInput& input) { return ::augur::invoke_observed(::augur::ContractSpec{"C-27", "e7cdedcb", "src/adoption-decisions/domain/top-rated.cpp:28"}, contracts::rank_top_rated_checks, [&]() -> std::vector<TopRatedVariant> { /* augur-inject:contract-wrap:e7cdedcb */
  std::map<std::string, const evolution_streams::Tide*> tideById;
  for (const auto& tide : input.tides) tideById[tide.id] = &tide;
  const EffectiveDecisions effective = effectiveDecisions(input.decisions);
  std::vector<TopRatedVariant> ranked;
  for (const auto& variant : input.variants) {
    const auto found = tideById.find(variant.tideId);
    const auto commit = evolution_streams::targetCommitOf(input.revisions, variant.id);
    if (found == tideById.end() || !commit || commit->empty()) continue;
    const auto& tide = *found->second;
    const auto status = playable_results::variantResultStatus({variant.id, commit, input.builds, input.artifacts});
    const auto metrics = collectAdoptionEvidence(status, {}, input.ratings).metrics;
    if (!status.targetBuild || metrics.ratingCount == 0 || !metrics.ratingScore) continue;
    if (*metrics.ratingScore < input.query.minScore) continue;
    TopRatedVariant entry;
    entry.variantId = variant.id;
    entry.variantSlug = variant.slug;
    entry.variantTitle = variant.title;
    entry.tideId = tide.id;
    entry.tideSlug = tide.slug;
    entry.tideTitle = tide.title;
    entry.tideStatus = evolution_streams::tideStatus(tide);
    entry.targetCommit = *commit;
    entry.buildId = status.targetBuild->id;
    entry.averageScore = *metrics.ratingScore;
    entry.ratingCount = metrics.ratingCount;
    if (const AdoptionDecision* decision = effective.get(variant.id)) {
      entry.latestDecision = TopRatedDecision{decision->id,        decision->verdict, decision->origin.value_or(DecisionOrigin::Human),
                                              decision->decidedBy, decision->reason,  decision->decidedAt};
    }
    ranked.push_back(std::move(entry));
  }
  std::stable_sort(ranked.begin(), ranked.end(), [](const TopRatedVariant& a, const TopRatedVariant& b) {
    if (a.averageScore != b.averageScore) return a.averageScore > b.averageScore;
    if (a.ratingCount != b.ratingCount) return a.ratingCount > b.ratingCount;
    return utf16Less(a.variantId, b.variantId);
  });
  if (static_cast<std::int64_t>(ranked.size()) > input.query.limit) ranked.resize(static_cast<std::size_t>(std::max<std::int64_t>(input.query.limit, 0)));
  return ranked;
}, input); /* augur-inject:contract-end:e7cdedcb */ }

void to_json(Json& j, const TopRatedQuery& v) {
  j = Json::object();
  j["limit"] = v.limit;
  j["minScore"] = jsonNumber(v.minScore);
}

void to_json(Json& j, const TopRatedDecision& v) {
  j = Json::object();
  j["id"] = v.id;
  j["verdict"] = v.verdict;
  j["origin"] = v.origin;
  j["decidedBy"] = v.decidedBy;
  j["reason"] = v.reason;
  j["decidedAt"] = v.decidedAt;
}

void to_json(Json& j, const TopRatedVariant& v) {
  j = Json::object();
  j["variantId"] = v.variantId;
  j["variantSlug"] = v.variantSlug;
  j["variantTitle"] = v.variantTitle;
  j["tideId"] = v.tideId;
  j["tideSlug"] = v.tideSlug;
  j["tideTitle"] = v.tideTitle;
  j["tideStatus"] = v.tideStatus;
  j["targetCommit"] = v.targetCommit;
  j["buildId"] = v.buildId;
  j["averageScore"] = jsonNumber(v.averageScore);
  j["ratingCount"] = v.ratingCount;
  putOpt(j, "latestDecision", v.latestDecision);
}

}  // namespace conflux::adoption_decisions
