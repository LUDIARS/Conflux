#include "adapters/http/host-origin-guard.hpp"

#include "adapters/http/responses.hpp"

namespace conflux::adapters::http {

std::optional<HttpResponse> admitWebRequest(const Headers& headers, const config::WebAccess& access) {
  const auto host = headers.find("host");
  if (!matchesHost(host == headers.end() ? std::nullopt : std::optional<std::string>(host->second), access.hosts)) {
    return jsonResponse(403, Json{{"error", "host_not_allowed"}});
  }
  const auto origin = headers.find("origin");
  if (origin != headers.end() && access.origins.count(origin->second) == 0) return jsonResponse(403, Json{{"error", "origin_not_allowed"}});
  return std::nullopt;
}

}  // namespace conflux::adapters::http
