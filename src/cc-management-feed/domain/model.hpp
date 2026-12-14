#pragma once
#include <cstdint>
#include <optional>
#include <string>

#include "evolution-streams/domain/model.hpp"
#include "shared/js-key-order.hpp"
#include "shared/json.hpp"

namespace conflux::cc_management_feed {

/**
 * A change Cf reports to the Cc CDGD management feed (Cc spec/feature/cdgd-management.md
 * CC-MGMT-02). The outbox keeps it until Cc has accepted or definitively refused it.
 * 'human' | 'ai' | 'system'.
 */
using SignalOrigin = evolution_streams::ProposalOrigin;

enum class SignalKind { Comment, Reply, AiSummary, Rating, Adoption, Build, Playtest, TideClosed };

enum class OutboxStatus { Pending, Delivered, Refused };

}  // namespace conflux::cc_management_feed

CONFLUX_ENUM_STRINGS(conflux::cc_management_feed::SignalKind,
                     {conflux::cc_management_feed::SignalKind::Comment, "comment"},
                     {conflux::cc_management_feed::SignalKind::Reply, "reply"},
                     {conflux::cc_management_feed::SignalKind::AiSummary, "ai-summary"},
                     {conflux::cc_management_feed::SignalKind::Rating, "rating"},
                     {conflux::cc_management_feed::SignalKind::Adoption, "adoption"},
                     {conflux::cc_management_feed::SignalKind::Build, "build"},
                     {conflux::cc_management_feed::SignalKind::Playtest, "playtest"},
                     {conflux::cc_management_feed::SignalKind::TideClosed, "tide-closed"})
CONFLUX_ENUM_STRINGS(conflux::cc_management_feed::OutboxStatus,
                     {conflux::cc_management_feed::OutboxStatus::Pending, "pending"},
                     {conflux::cc_management_feed::OutboxStatus::Delivered, "delivered"},
                     {conflux::cc_management_feed::OutboxStatus::Refused, "refused"})

namespace conflux::cc_management_feed {

struct ManagementSignal {
  /** Idempotency key on the Cc side; one per stored change. */
  std::string eventKey;
  SignalKind kind = SignalKind::Comment;
  std::string projectCode;
  std::string targetKey;
  SignalOrigin origin = SignalOrigin::Human;
  std::string summary;
  std::string observedAt;
  bool operator==(const ManagementSignal&) const = default;
};

struct OutboxEntry {
  /** Same value as signal.eventKey so a record is enqueued at most once. */
  std::string id;
  std::string projectCode;
  ManagementSignal signal;
  OutboxStatus status = OutboxStatus::Pending;
  std::int64_t attempts = 0;
  std::string nextAttemptAt;
  std::optional<std::string> lastResult;
  std::string createdAt;
  std::string updatedAt;
  /** Stored property order (bookkeeping for JSON output; see shared/js-key-order.hpp). */
  JsKeyOrder keyOrder{};
  bool operator==(const OutboxEntry&) const = default;
};

void to_json(Json& j, const ManagementSignal& v);
void from_json(const Json& j, ManagementSignal& v);
void to_json(Json& j, const OutboxEntry& v);
void from_json(const Json& j, OutboxEntry& v);

}  // namespace conflux::cc_management_feed
