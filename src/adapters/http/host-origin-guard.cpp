#include "adapters/http/host-origin-guard.hpp"

#include "adapters/http/responses.hpp"
#include "augur/contract_runtime.hpp" /* augur-inject:import:97da71e6 */
#include "../../../contracts/admit-web-request.contract.hpp" /* augur-inject:contract-predicate:f407bd55 */

namespace conflux::adapters::http {

std::optional<HttpResponse> admitWebRequest(const Headers& headers, const config::WebAccess& access) { return ::augur::invoke_observed(::augur::ContractSpec{"C-17", "44148ff6", "src/adapters/http/host-origin-guard.cpp:7"}, contracts::admit_web_request_checks, [&]() -> std::optional<HttpResponse> { /* augur-inject:contract-wrap:44148ff6 */
  const auto host = headers.find("host");
  if (!matchesHost(host == headers.end() ? std::nullopt : std::optional<std::string>(host->second), access.hosts)) {
    return jsonResponse(403, Json{{"error", "host_not_allowed"}});
  }
  const auto origin = headers.find("origin");
  if (origin != headers.end() && access.origins.count(origin->second) == 0) return jsonResponse(403, Json{{"error", "origin_not_allowed"}});
  return std::nullopt;
}, headers, access); /* augur-inject:contract-end:44148ff6 */ }

}  // namespace conflux::adapters::http
