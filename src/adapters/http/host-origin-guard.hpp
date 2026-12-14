#pragma once
#include <optional>

#include "adapters/config/web-access.hpp"
#include "adapters/http/host-matching.hpp"
#include "adapters/http/http-types.hpp"

namespace conflux::adapters::http {

/**
 * Admission check run before routing. Unknown Host is refused (DNS rebinding); an Origin,
 * when the browser sends one (POST, module scripts, fetch), must be in the exact set.
 * Returns the refusal (403 host_not_allowed / origin_not_allowed), or nullopt when the
 * request may proceed. (C-17)
 */
std::optional<HttpResponse> admitWebRequest(const Headers& headers, const config::WebAccess& access);

}  // namespace conflux::adapters::http
