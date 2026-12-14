#pragma once
#include <optional>
#include <string>
#include <variant>

#include "adapters/cc/cc-http-client.hpp"
#include "shared/external-outcome.hpp"

namespace conflux::adapters::cc {

/**
 * Shared mapping of an HTTP result to an external outcome for Cc command routes.
 * 404/405 mean the route is not deployed on this Cc: nothing was applied (`not_connected`).
 * `accept(body)` returns nullopt when the 2xx body lacks a required member.
 */
template <class T, class Accept>
ExternalOutcome<T> commandOutcome(const HttpOutcome& result, Accept&& accept) {
  if (const auto* n = std::get_if<NotConnected>(&result)) return *n;
  if (const auto* u = std::get_if<UnknownOutcome>(&result)) return *u;
  const auto& r = std::get<CcResponse>(result);
  const int status = r.status;
  if (status == 404 || status == 405) return NotConnected{"Cc に経路がありません (" + std::to_string(status) + ")"};
  if (status >= 500) return UnknownOutcome{"Cc エラー " + std::to_string(status)};
  if (status >= 400) return Rejected{status, detailOf(r.body)};
  if (status >= 200 && status < 300) {
    std::optional<T> value = accept(r.body);
    if (!value) return UnknownOutcome{"Cc の応答に必要な項目がありません"};
    return Accepted<T>{std::move(*value)};
  }
  return UnknownOutcome{"想定外のステータス " + std::to_string(status)};
}

}  // namespace conflux::adapters::cc
