#pragma once
#include <optional>
#include <string>

#include "adapters/config/load-config.hpp"
#include "adapters/http/http-types.hpp"

namespace conflux::adapters::http {

struct HookAccess {
  std::optional<std::string> hookToken;
  config::ConfluxMode mode = config::ConfluxMode::Org;
};

/**
 * Trusted machine routes. Host / Origin admission (host-origin-guard) has already run.
 * - CONFLUX_HOOK_TOKEN set (either mode): every caller, loopback included, must present it
 *   as a Bearer token; otherwise 401.
 * - Unset in `org` mode: hook intake is closed (503).
 * - Unset in `solo` mode (personal product on this PC): only loopback callers that send no
 *   Authorization header are admitted. A loopback caller sending credentials gets 401
 *   (there is nothing to match); any other peer, including an unknown one, gets 503.
 * Returns the refusal, or nullopt when admitted.
 */
std::optional<HttpResponse> checkHookToken(const HttpRequest& req, const HookAccess& access);

}  // namespace conflux::adapters::http
