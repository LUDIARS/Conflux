#pragma once
/**
 * Outcome of a call to an external system (Cc, build hook, deploy target).
 *
 * - NotConnected: nothing was delivered (endpoint absent / not configured / refused).
 *   Safe to send again later; never shown as success.
 * - Unknown: the request may or may not have been applied (timeout, 5xx).
 *   Must be reconciled before any resend.
 */
#include <string>
#include <variant>

namespace conflux {

template <class T>
struct Accepted {
  T value;
};
struct Rejected {
  int status = 0;
  std::string detail;
};
struct NotConnected {
  std::string reason;
};
struct UnknownOutcome {
  std::string reason;
};

template <class T>
using ExternalOutcome = std::variant<Accepted<T>, Rejected, NotConnected, UnknownOutcome>;

/** `{ accepted: true }` payload. */
struct AcceptedTrue {};

template <class T>
std::string describeExternalOutcome(const ExternalOutcome<T>& outcome) {
  if (std::holds_alternative<Accepted<T>>(outcome)) return "受理";
  if (const auto* r = std::get_if<Rejected>(&outcome)) return "拒否 (" + std::to_string(r->status) + "): " + r->detail;
  if (const auto* n = std::get_if<NotConnected>(&outcome)) return "未接続: " + n->reason;
  return "結果不明: " + std::get<UnknownOutcome>(outcome).reason;
}

}  // namespace conflux
