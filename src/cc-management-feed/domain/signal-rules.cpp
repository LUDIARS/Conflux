#include "cc-management-feed/domain/signal-rules.hpp"

#include <algorithm>
#include <stdexcept>

#include "shared/js-number.hpp"
#include "shared/runtime.hpp"
#include "shared/text.hpp"

namespace conflux::cc_management_feed {

std::string clip(const std::string& text) {
  const std::string flat = jsTrim(collapseJsWhitespace(text));
  if (utf16Length(flat) <= SUMMARY_LIMIT) return flat;
  // The receiver counts UTF-16 units. Keep the last code point whole before the ellipsis.
  return utf16Prefix(flat, SUMMARY_LIMIT - 1) + "…";
}

std::string variantTarget(const std::string& variantId) { return "variant/" + variantId; }

std::string tideTarget(const std::string& tideId) { return "tide/" + tideId; }

ManagementSignal commentSignal(const play_feedback::Comment& comment) {
  const auto* human = std::get_if<play_feedback::HumanAuthor>(&comment.author);
  const bool ai = human == nullptr;
  const std::string who = human != nullptr ? human->name : std::get<play_feedback::AiSummaryAuthor>(comment.author).agent;
  ManagementSignal s;
  s.eventKey = "cf:comment:" + comment.id;
  s.kind = ai ? SignalKind::AiSummary : (comment.parentId && !comment.parentId->empty() ? SignalKind::Reply : SignalKind::Comment);
  s.projectCode = comment.projectCode;
  s.targetKey = variantTarget(comment.variantId);
  s.origin = ai ? SignalOrigin::Ai : SignalOrigin::Human;
  s.summary = clip(who + ": " + comment.body);
  s.observedAt = comment.createdAt;
  return s;
}

ManagementSignal ratingSignal(const play_feedback::Rating& rating) {
  std::string scores;
  for (const auto& [axis, score] : rating.scores) {
    if (!scores.empty()) scores += ", ";
    scores += axis + "=" + jsNumberToString(score);
  }
  ManagementSignal s;
  s.eventKey = "cf:rating:" + rating.id;
  s.kind = SignalKind::Rating;
  s.projectCode = rating.projectCode;
  s.targetKey = variantTarget(rating.variantId);
  s.origin = SignalOrigin::Human;
  s.summary = clip(rating.rater + " の評価 (" + utf16Prefix(rating.playedBuild.commit, 12) + "): " + scores);
  s.observedAt = rating.createdAt;
  return s;
}

OutboxEntry newEntry(const ManagementSignal& signal, const std::string& now) {
  OutboxEntry e;
  e.id = signal.eventKey;
  e.projectCode = signal.projectCode;
  e.signal = signal;
  e.status = OutboxStatus::Pending;
  e.attempts = 0;
  e.nextAttemptAt = now;
  e.createdAt = now;
  e.updatedAt = now;
  return e;
}

bool isDue(const OutboxEntry& entry, const std::string& now) {
  return entry.status == OutboxStatus::Pending && !utf16Less(now, entry.nextAttemptAt);
}

std::string nextAttemptAfter(const std::string& now, std::int64_t attempts) {
  const long long exponent = std::min<long long>(attempts - 1, 10);
  double factor = 1;
  for (long long k = 0; k < exponent; ++k) factor *= 2;
  if (exponent < 0) {
    for (long long k = 0; k > exponent; --k) factor /= 2;
  }
  const double delay = std::min(static_cast<double>(MAX_BACKOFF_MS), static_cast<double>(BASE_BACKOFF_MS) * factor);
  const long long base = epochMsFromIso(now);
  // Date.parse failure yields NaN and toISOString throws RangeError; mirror the throw.
  if (base == -1 && now.rfind("1969-12-31T23:59:59.999", 0) != 0) throw std::range_error("Invalid time value");
  return isoFromEpochMs(base + static_cast<long long>(delay));
}

}  // namespace conflux::cc_management_feed
