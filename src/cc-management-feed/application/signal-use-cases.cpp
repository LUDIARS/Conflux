#include "cc-management-feed/application/signal-use-cases.hpp"

#include <algorithm>
#include <exception>
#include <iostream>
#include <vector>

#include "cc-management-feed/domain/signal-rules.hpp"

namespace conflux::cc_management_feed {

void queueSignal(const SignalQueueDeps& deps, const ManagementSignal& signal, const std::string& now) {
  deps.signalsSerial->run(signal.eventKey, [&] {
    if (deps.signals->get(signal.eventKey)) return;
    deps.signals->put(newEntry(signal, now));
  });
}

void queueStoredSignal(const SignalQueueDeps& deps, const ManagementSignal& signal) {
  try {
    queueSignal(deps, signal, deps.clock->now());
  } catch (const std::exception& error) {
    std::cerr << "[conflux] management signal queue failed: " << error.what() << "\n";
  } catch (...) {
    std::cerr << "[conflux] management signal queue failed: unknown error\n";
  }
}

void queueFeedbackSignals(const SignalQueueDeps& deps, const StoredFeedback& stored) {
  const auto now = deps.clock->now();
  std::vector<ManagementSignal> signals;
  if (stored.comment) signals.push_back(commentSignal(*stored.comment));
  if (stored.rating) signals.push_back(ratingSignal(*stored.rating));
  for (const auto& signal : signals) queueSignal(deps, signal, now);
}

std::int64_t deliverDueSignals(const SignalDeps& deps, std::int64_t limit) {
  const auto now = deps.clock->now();
  std::vector<OutboxEntry> due;
  for (auto& entry : deps.signals->listAll()) {
    if (isDue(entry, now)) due.push_back(std::move(entry));
  }
  // Array#sort is stable; localeCompare on ISO timestamps orders them like plain comparison.
  std::stable_sort(due.begin(), due.end(), [](const OutboxEntry& a, const OutboxEntry& b) { return a.createdAt < b.createdAt; });
  if (limit < 0) limit = 0;
  if (due.size() > static_cast<std::size_t>(limit)) due.resize(static_cast<std::size_t>(limit));
  for (const auto& entry : due) {
    const auto outcome = deps.managementEvents->send(entry.signal);
    deps.signals->put(afterAttempt(entry, outcome, deps.clock->now()));
  }
  return static_cast<std::int64_t>(due.size());
}

}  // namespace conflux::cc_management_feed
