#pragma once
#include <cstdint>
#include <memory>
#include <optional>
#include <string>

#include "cc-management-feed/domain/model.hpp"
#include "cc-management-feed/ports.hpp"
#include "play-feedback/domain/model.hpp"
#include "shared/record-store.hpp"
#include "shared/runtime.hpp"
#include "shared/serial-by-key.hpp"

namespace conflux::cc_management_feed {

/** `{ signals, managementEvents, clock }`; `signalsSerial` is the `serialByKey(deps.signals, …)` scope. */
struct SignalDeps {
  std::shared_ptr<RecordStore<OutboxEntry>> signals;
  std::shared_ptr<CcManagementEventsGateway> managementEvents;
  std::shared_ptr<Clock> clock;
  std::shared_ptr<KeyedSerializer> signalsSerial;

  SignalDeps() = default;
  template <class D>
  SignalDeps(const D& d)  // NOLINT(google-explicit-constructor)
      : signals(d.signals), managementEvents(d.managementEvents), clock(d.clock), signalsSerial(d.signalsSerial) {}
};

/** `Pick<SignalDeps, 'signals' | 'clock'>`. */
struct SignalQueueDeps {
  std::shared_ptr<RecordStore<OutboxEntry>> signals;
  std::shared_ptr<Clock> clock;
  std::shared_ptr<KeyedSerializer> signalsSerial;

  SignalQueueDeps() = default;
  template <class D>
  SignalQueueDeps(const D& d)  // NOLINT(google-explicit-constructor)
      : signals(d.signals), clock(d.clock), signalsSerial(d.signalsSerial) {}
};

void queueSignal(const SignalQueueDeps& deps, const ManagementSignal& signal, const std::string& now);

/** Call only after the source save has succeeded. An outbox failure leaves that save intact. */
void queueStoredSignal(const SignalQueueDeps& deps, const ManagementSignal& signal);

/** `{ comment?, rating? }`: what a feedback use case stored. */
struct StoredFeedback {
  std::optional<play_feedback::Comment> comment;
  std::optional<play_feedback::Rating> rating;
};

/**
 * Queues stored feedback for the Cc management feed. Called after the comment/rating is
 * stored; a record already queued is left as is, so replays never duplicate it.
 */
void queueFeedbackSignals(const SignalQueueDeps& deps, const StoredFeedback& stored);

/**
 * Sends due entries one at a time. Returns how many were attempted. Each result is
 * stored before the next send, so a crash re-sends at most one entry (Cc dedupes it).
 */
std::int64_t deliverDueSignals(const SignalDeps& deps, std::int64_t limit = 20);

}  // namespace conflux::cc_management_feed
