#pragma once
#include <cstddef>
#include <string>

#include "cc-management-feed/domain/model.hpp"
#include "play-feedback/domain/model.hpp"
#include "shared/external-outcome.hpp"

namespace conflux::cc_management_feed {

/** Cc keeps summaries to 2000 characters (UTF-16 code units). */
inline constexpr std::size_t SUMMARY_LIMIT = 2000;
/** Retry delays grow to this ceiling so a long Cc outage does not spin. */
inline constexpr long long MAX_BACKOFF_MS = 30LL * 60 * 1000;
inline constexpr long long BASE_BACKOFF_MS = 15LL * 1000;

/** Collapses whitespace and keeps the summary within SUMMARY_LIMIT, ending a cut text with '…'. */
std::string clip(const std::string& text);

std::string variantTarget(const std::string& variantId);
std::string tideTarget(const std::string& tideId);

/**
 * AI summaries are reported as origin=ai so Cc never treats an AI's own output as a
 * new human request (CC-MGMT-INV-06).
 */
ManagementSignal commentSignal(const play_feedback::Comment& comment);

ManagementSignal ratingSignal(const play_feedback::Rating& rating);

OutboxEntry newEntry(const ManagementSignal& signal, const std::string& now);

bool isDue(const OutboxEntry& entry, const std::string& now);

/** Retry instant `now + delay` for the n-th attempt, as `new Date(Date.parse(now) + delay).toISOString()`. */
std::string nextAttemptAfter(const std::string& now, std::int64_t attempts);

/**
 * Next outbox state after one send. Cc is idempotent per event key, so both
 * `not_connected` and `unknown` are retried with the same key; only an explicit
 * 4xx refusal stops retrying.
 */
template <class T>
OutboxEntry afterAttempt(const OutboxEntry& entry, const ExternalOutcome<T>& outcome, const std::string& now) {
  OutboxEntry next = entry;
  next.attempts = entry.attempts + 1;
  next.lastResult = describeExternalOutcome(outcome);
  next.updatedAt = now;
  if (std::holds_alternative<Accepted<T>>(outcome)) {
    next.status = OutboxStatus::Delivered;
  } else if (std::holds_alternative<Rejected>(outcome)) {
    next.status = OutboxStatus::Refused;
  } else {
    next.nextAttemptAt = nextAttemptAfter(now, next.attempts);
  }
  return next;
}

}  // namespace conflux::cc_management_feed
