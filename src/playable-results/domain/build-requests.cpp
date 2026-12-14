#include "playable-results/domain/build-requests.hpp"

#include <algorithm>

#include "shared/text.hpp"
#include "augur/contract_runtime.hpp" /* augur-inject:import:72001f40 */
#include "../../../contracts/plan-flow-build.contract.hpp" /* augur-inject:contract-predicate:e5bdf1d9 */

namespace conflux::playable_results {

namespace {

/** /^[0-9a-f]{7,40}$/ */
bool matchesCommit(const std::string& s) {
  if (s.size() < 7 || s.size() > 40) return false;
  return std::all_of(s.begin(), s.end(), [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); });
}

Build newBuild(const std::string& id, const BuildTarget& target, BuildOrigin origin, std::string dedupeKey, const std::string& at) {
  Build b;
  b.id = id;
  b.projectCode = target.projectCode;
  b.tideId = target.tideId;
  b.variantId = target.variantId;
  b.commit = target.commit;
  b.origin = origin;
  b.dedupeKey = std::move(dedupeKey);
  b.state = BuildState::Requested;
  b.eventSeq = 0;
  b.requestedAt = at;
  b.updatedAt = at;
  return b;
}

}  // namespace

std::string buildDedupeKey(const BuildTarget& target, BuildOrigin origin, std::int64_t attempt) {
  std::string base = "cf-build:" + target.projectCode + ":" + target.variantId + ":" + target.commit;
  // Flow triggers for the same commit collapse to one request; only explicit retries add an attempt suffix.
  return origin == BuildOrigin::ManualRetry ? base + ":retry-" + std::to_string(attempt) : base;
}

const Build& buildOf(const BuildRequestPlan& plan) {
  return std::visit([](const auto& p) -> const Build& { return p.build; }, plan);
}

Result<BuildRequestPlan> planFlowBuild(const std::vector<Build>& existing, const project_workspaces::BuildSettings& settings,
                                       const BuildTarget& target, BuildOrigin origin, const BuildStamp& stamp) { return ::augur::invoke_observed(::augur::ContractSpec{"C-12", "2d5c5e49", "src/playable-results/domain/build-requests.cpp:45"}, contracts::plan_flow_build_checks, [&]() -> Result<BuildRequestPlan> { /* augur-inject:contract-wrap:2d5c5e49 */
  if (!matchesCommit(target.commit)) return fail("invalid_commit", "コミットは 7〜40 桁の 16 進で指定してください");
  if (origin != BuildOrigin::HookReported && origin != BuildOrigin::ManualRetry) {
    const auto trigger = triggerOf(origin);
    if (!trigger || std::find(settings.triggers.begin(), settings.triggers.end(), *trigger) == settings.triggers.end()) {
      return fail("trigger_not_configured", "ビルド契機 " + std::string(toString(origin)) + " はこのプロジェクトで設定されていません");
    }
  }
  const std::string key = buildDedupeKey(target, origin);
  const auto same = std::find_if(existing.begin(), existing.end(), [&](const Build& b) { return b.dedupeKey == key; });
  if (same != existing.end()) return BuildRequestPlan{BuildRequestExisting{*same}};
  return BuildRequestPlan{BuildRequestSend{newBuild(stamp.id, target, origin, key, stamp.at)}};
}, existing, settings, target, origin, stamp); /* augur-inject:contract-end:2d5c5e49 */ }

Result<Build> planRetry(const std::vector<Build>& builds, const Build& failed, const BuildStamp& stamp) {
  std::vector<const Build*> sameCommit;
  for (const auto& b : builds) {
    if (b.variantId == failed.variantId && b.commit == failed.commit) sameCommit.push_back(&b);
  }
  std::stable_sort(sameCommit.begin(), sameCommit.end(),
                   [](const Build* a, const Build* b) { return utf16Less(a->requestedAt, b->requestedAt); });
  if (sameCommit.empty() || sameCommit.back()->id != failed.id) {
    return fail("not_latest_attempt", "最新の試行ではないビルドは再実行できません");
  }
  if (failed.state != BuildState::Failed && failed.state != BuildState::NotConnected) {
    return fail("retry_not_allowed", "失敗または未接続のビルドだけ再実行できます (結果不明は先に照合してください)");
  }
  const auto attempt =
      std::count_if(sameCommit.begin(), sameCommit.end(), [](const Build* b) { return b->origin == BuildOrigin::ManualRetry; }) + 1;
  const BuildTarget target{failed.projectCode, failed.tideId, failed.variantId, failed.commit};
  Build retry = newBuild(stamp.id, target, BuildOrigin::ManualRetry,
                         buildDedupeKey(target, BuildOrigin::ManualRetry, static_cast<std::int64_t>(attempt)), stamp.at);
  retry.retryOf = failed.id;
  return retry;
}

void to_json(Json& j, const BuildRequestPlan& v) {
  j = Json::object();
  j["action"] = std::holds_alternative<BuildRequestSend>(v) ? "send" : "existing";
  j["build"] = buildOf(v);
}

}  // namespace conflux::playable_results
