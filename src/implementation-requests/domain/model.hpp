#pragma once
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include "flow-isolation/domain/selection-record.hpp"
#include "flow-isolation/domain/selection.hpp"
#include "shared/js-key-order.hpp"
#include "shared/json.hpp"

namespace conflux::implementation_requests {

/**
 * - pending:   stored, not yet handed to Cc.
 * - requested: handed to Cc, response not recorded yet (a crash here must be reconciled).
 * - spawned:   Cc accepted and returned a session.
 * - rejected:  Cc refused; a new request is needed after fixing the cause.
 * - unknown:   delivery may have happened; reconcile by idempotency key, never resend blindly.
 * - not_sent:  Cc spawn route not connected; nothing was delivered, safe to send later.
 */
enum class RequestState { Pending, Requested, Spawned, Rejected, Unknown, NotSent };

enum class AttemptResult { Accepted, Rejected, NotConnected, Unknown, ReconciledFound, ReconciledAbsent, ReconcileFailed };

}  // namespace conflux::implementation_requests

CONFLUX_ENUM_STRINGS(conflux::implementation_requests::RequestState,
                     {conflux::implementation_requests::RequestState::Pending, "pending"},
                     {conflux::implementation_requests::RequestState::Requested, "requested"},
                     {conflux::implementation_requests::RequestState::Spawned, "spawned"},
                     {conflux::implementation_requests::RequestState::Rejected, "rejected"},
                     {conflux::implementation_requests::RequestState::Unknown, "unknown"},
                     {conflux::implementation_requests::RequestState::NotSent, "not_sent"})
CONFLUX_ENUM_STRINGS(conflux::implementation_requests::AttemptResult,
                     {conflux::implementation_requests::AttemptResult::Accepted, "accepted"},
                     {conflux::implementation_requests::AttemptResult::Rejected, "rejected"},
                     {conflux::implementation_requests::AttemptResult::NotConnected, "not_connected"},
                     {conflux::implementation_requests::AttemptResult::Unknown, "unknown"},
                     {conflux::implementation_requests::AttemptResult::ReconciledFound, "reconciled_found"},
                     {conflux::implementation_requests::AttemptResult::ReconciledAbsent, "reconciled_absent"},
                     {conflux::implementation_requests::AttemptResult::ReconcileFailed, "reconcile_failed"})

namespace conflux::implementation_requests {

struct RequestAttempt {
  std::string at;
  AttemptResult result = AttemptResult::Unknown;
  std::optional<std::string> detail;
  bool operator==(const RequestAttempt&) const = default;
};

struct ImplementationRequest {
  std::string id;
  std::string projectCode;
  std::string tideId;
  std::string variantId;
  std::string destinationId;
  std::string title;
  std::string brief;
  std::string task;
  std::vector<std::string> sourceCommentIds;
  flow_isolation::FlowSelection selection;
  std::string idempotencyKey;
  std::string requestedBy;
  RequestState state = RequestState::Pending;
  std::optional<std::string> ccSessionId;
  std::optional<std::string> ccRunId;
  /** Outcome of registering the flow selection for the spawned session on the Cc harness. */
  std::optional<flow_isolation::SelectionState> harnessSelection;
  std::vector<RequestAttempt> attempts;
  std::string createdAt;
  std::string updatedAt;
  /** Stored property order (bookkeeping for JSON output; see shared/js-key-order.hpp). */
  JsKeyOrder keyOrder{};
  bool operator==(const ImplementationRequest&) const = default;
};

struct SpawnAccepted {
  std::string sessionId;
  std::optional<std::string> runId;
};

/** `kind: 'found'`. */
struct SpawnFound {
  std::string sessionId;
  std::optional<std::string> runId;
};
/** `kind: 'absent'`. */
struct SpawnAbsent {};
/** `kind: 'unavailable'`. */
struct SpawnUnavailable {
  std::string reason;
};
using SpawnLookup = std::variant<SpawnFound, SpawnAbsent, SpawnUnavailable>;

void to_json(Json& j, const RequestAttempt& v);
void from_json(const Json& j, RequestAttempt& v);
void to_json(Json& j, const ImplementationRequest& v);
void from_json(const Json& j, ImplementationRequest& v);

}  // namespace conflux::implementation_requests
