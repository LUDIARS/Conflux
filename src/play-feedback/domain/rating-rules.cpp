#include "play-feedback/domain/rating-rules.hpp"

#include <algorithm>
#include <iterator>
#include <utility>

#include "shared/js-number.hpp"
#include "shared/text.hpp"
#include "augur/contract_runtime.hpp" /* augur-inject:import:e2f3b3f1 */
#include "../../../contracts/summarize-ratings.contract.hpp" /* augur-inject:contract-predicate:d2e0b986 */

namespace conflux::play_feedback {

Result<Rating> planRating(const std::optional<project_workspaces::RatingScale>& scale, const RatingDraft& draft,
                          const RatingStamp& stamp) {
  if (!scale) return fail("rating_scale_undecided", "評価尺度がプロジェクト設定で未定義のため評価は受け付けられません");
  if (jsTrim(draft.rater).empty()) return fail("missing_author", "評価者名を入力してください");
  const auto keys = draft.scores.keys();
  if (keys.size() != scale->items.size() ||
      std::any_of(scale->items.begin(), scale->items.end(),
                  [&](const project_workspaces::RatingItem& i) { return std::find(keys.begin(), keys.end(), i.key) == keys.end(); })) {
    return fail("invalid_scores", "評価項目がプロジェクトの評価尺度と一致しません");
  }
  for (const auto& item : scale->items) {
    const double* v = draft.scores.get(item.key);
    if (v == nullptr || !jsIsInteger(*v) || *v < scale->min || *v > scale->max) {
      return fail("invalid_scores", "評価 " + item.key + " は " + jsNumberToString(scale->min) + "〜" + jsNumberToString(scale->max) +
                                        " の整数で指定してください");
    }
  }
  Rating rating;
  rating.id = stamp.id;
  rating.projectCode = draft.projectCode;
  rating.tideId = draft.tideId;
  rating.variantId = draft.variantId;
  rating.playedBuild = draft.playedBuild;
  rating.rater = jsTrim(draft.rater);
  rating.scores = draft.scores;
  rating.scale = *scale;
  rating.source = draft.source;
  rating.createdAt = stamp.at;
  return rating;
}

std::vector<BuildRatingSummary> summarizeRatings(const std::vector<Rating>& ratings, const std::optional<std::string>& currentBuildId) { return ::augur::invoke_observed(::augur::ContractSpec{"C-6", "4c752917", "src/play-feedback/domain/rating-rules.cpp:43"}, contracts::summarize_ratings_checks, [&]() -> std::vector<BuildRatingSummary> { /* augur-inject:contract-wrap:4c752917 */
  // Map<buildId, Rating[]> in first-seen order.
  std::vector<std::pair<std::string, std::vector<const Rating*>>> groups;
  for (const auto& r : ratings) {
    auto it = std::find_if(groups.begin(), groups.end(), [&](const auto& g) { return g.first == r.playedBuild.buildId; });
    if (it == groups.end()) {
      groups.emplace_back(r.playedBuild.buildId, std::vector<const Rating*>{});
      it = std::prev(groups.end());
    }
    it->second.push_back(&r);
  }
  struct Total {
    std::string key;
    double sum;
    double n;
  };
  std::vector<BuildRatingSummary> summaries;
  for (const auto& [buildId, list] : groups) {
    std::vector<Total> totals;
    for (const auto* r : list) {
      for (const auto& [key, value] : r->scores) {
        auto t = std::find_if(totals.begin(), totals.end(), [&](const Total& x) { return x.key == key; });
        if (t == totals.end()) totals.push_back(Total{key, value, 1});
        else {
          t->sum += value;
          t->n += 1;
        }
      }
    }
    BuildRatingSummary s;
    s.buildId = buildId;
    s.commit = list.front()->playedBuild.commit;
    s.count = static_cast<std::int64_t>(list.size());
    for (const auto& t : totals) s.averages.set(t.key, jsMathRound((t.sum / t.n) * 100) / 100);
    s.isCurrent = currentBuildId.has_value() && buildId == *currentBuildId;
    summaries.push_back(std::move(s));
  }
  auto latestOf = [&](const BuildRatingSummary& s) {
    std::string m;
    for (const auto& r : ratings) {
      if (r.playedBuild.buildId == s.buildId && utf16Less(m, r.createdAt)) m = r.createdAt;
    }
    return m;
  };
  // The TypeScript comparator never answers "equal" (ties report -1); V8's sort then yields the
  // input order reversed among ties. Reversing first and sorting stably reproduces that.
  std::reverse(summaries.begin(), summaries.end());
  std::vector<std::pair<BuildRatingSummary, std::string>> keyed;
  for (auto& s : summaries) {
    std::string latest = latestOf(s);
    keyed.emplace_back(std::move(s), std::move(latest));
  }
  std::stable_sort(keyed.begin(), keyed.end(), [](const auto& a, const auto& b) {
    if (a.first.isCurrent != b.first.isCurrent) return a.first.isCurrent;
    return utf16Less(b.second, a.second);
  });
  std::vector<BuildRatingSummary> out;
  for (auto& k : keyed) out.push_back(std::move(k.first));
  return out;
}, ratings, currentBuildId); /* augur-inject:contract-end:4c752917 */ }

void to_json(Json& j, const BuildRatingSummary& v) {
  j = Json::object();
  j["buildId"] = v.buildId;
  j["commit"] = v.commit;
  j["count"] = v.count;
  j["averages"] = v.averages;
  j["isCurrent"] = v.isCurrent;
}

}  // namespace conflux::play_feedback
