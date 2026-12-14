#include "playable-results/application/playtest-use-case.hpp"

#include <string>
#include <string_view>

#include "cc-management-feed/application/signal-use-cases.hpp"
#include "cc-management-feed/domain/outcome-signals.hpp"
#include "shared/runtime.hpp"
#include "shared/text.hpp"

namespace conflux::playable_results {

namespace {

bool isAsciiAlnum(char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'); }
bool isDigit(char c) { return c >= '0' && c <= '9'; }

/** `/^[A-Za-z0-9][A-Za-z0-9._:/#-]{0,187}$/` (CC-MGMT-02 allows 200 characters for `cf:playtest:<id>`). */
bool isResultId(std::string_view id) {
  if (id.empty() || id.size() > 188 || !isAsciiAlnum(id[0])) return false;
  for (std::size_t i = 1; i < id.size(); ++i) {
    const char c = id[i];
    if (!isAsciiAlnum(c) && c != '.' && c != '_' && c != ':' && c != '/' && c != '#' && c != '-') return false;
  }
  return true;
}

/** `/^\d{4}-\d{2}-\d{2}T\d{2}:\d{2}:\d{2}(?:\.\d{3})?Z$/`. */
bool isUtcTimestamp(std::string_view s) {
  const std::string_view shape = "dddd-dd-ddTdd:dd:dd";
  if (s.size() != 20 && s.size() != 24) return false;
  for (std::size_t i = 0; i < shape.size(); ++i) {
    if (shape[i] == 'd' ? !isDigit(s[i]) : s[i] != shape[i]) return false;
  }
  if (s.size() == 24 && (s[19] != '.' || !isDigit(s[20]) || !isDigit(s[21]) || !isDigit(s[22]))) return false;
  return s.back() == 'Z';
}

int field(std::string_view s, std::size_t at, std::size_t len) {
  int v = 0;
  for (std::size_t i = at; i < at + len; ++i) v = v * 10 + (s[i] - '0');
  return v;
}

/**
 * `Date.parse` of a string that already matches the UTC timestamp shape, or nullopt for NaN.
 * V8 accepts day 1..31 in any month (rolling over), and 24:00:00(.000) as the next midnight.
 */
std::optional<long long> parseUtcTimestamp(const std::string& s) {
  const int mo = field(s, 5, 2), d = field(s, 8, 2), h = field(s, 11, 2), mi = field(s, 14, 2), sec = field(s, 17, 2);
  const int ms = s.size() == 24 ? field(s, 20, 3) : 0;
  if (mo < 1 || mo > 12 || d < 1 || d > 31 || mi > 59 || sec > 59) return std::nullopt;
  if (h > 24 || (h == 24 && (mi != 0 || sec != 0 || ms != 0))) return std::nullopt;
  if (field(s, 0, 4) < 1970) return -1;  // before the epoch: rejected by `at < 0` like any negative time
  return epochMsFromIso(s);
}

}  // namespace

Result<PlaytestResult> recordPlaytestResult(const PlaytestDeps& deps, const PlaytestResult& input) {
  const auto summary = jsTrim(input.summary);
  const auto at = isUtcTimestamp(input.observedAt) ? parseUtcTimestamp(input.observedAt) : std::nullopt;
  if (!isResultId(input.id) || summary.empty() || !at || *at < 0) {
    return fail("invalid_playtest_result", "試遊結果の ID・要約・観測時刻を確認してください");
  }
  const auto observedAt = isoFromEpochMs(*at);
  const auto canonical = input.observedAt.size() == 20 ? input.observedAt.substr(0, 19) + ".000Z" : input.observedAt;
  if (observedAt != canonical) return fail("invalid_playtest_result", "試遊結果の観測時刻を確認してください");
  PlaytestResult result = input;
  result.summary = summary;
  result.observedAt = observedAt;
  return deps.playtestResultsSerial->run(result.id, [&]() -> Result<PlaytestResult> {
    const auto existing = deps.playtestResults->get(result.id);
    if (existing && !(*existing == result)) return fail("playtest_result_conflict", "この試遊結果 ID は別の記録に使用されています");
    if (!existing) {
      const auto build = deps.builds->get(result.buildId);
      if (!build || build->projectCode != result.projectCode || build->variantId != result.variantId || build->commit != result.commit ||
          build->state != BuildState::Succeeded) {
        return fail("playtest_build_mismatch", "試遊結果の対象が成功したビルドの記録と一致しません");
      }
      deps.playtestResults->put(result);
    }
    const PlaytestResult saved = existing ? *existing : result;
    cc_management_feed::queueStoredSignal(deps, cc_management_feed::playtestSignal(saved));
    return saved;
  });
}

}  // namespace conflux::playable_results
