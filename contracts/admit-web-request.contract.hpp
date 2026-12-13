#pragma once
#include <optional>
#include <string>

#include "adapters/http/host-matching.hpp"
#include "adapters/http/host-origin-guard.hpp"
#include "augur/contract_runtime.hpp"

/** C-17: a request passes only with an allowed Host and, when present, an Origin in the exact set. */
namespace contracts {
inline const auto admit_web_request_checks = augur::post_only(
    [](const std::optional<conflux::adapters::http::HttpResponse>& refusal, const conflux::adapters::http::Headers& headers,
       const conflux::adapters::config::WebAccess& access) -> augur::Verdict {
      const auto host = headers.find("host");
      const bool hostOk = conflux::adapters::http::matchesHost(
          host == headers.end() ? std::nullopt : std::optional<std::string>(host->second), access.hosts);
      const auto origin = headers.find("origin");
      const bool originOk = origin == headers.end() || access.origins.count(origin->second) > 0;
      if (!refusal) return hostOk && originOk ? augur::pass() : augur::fail("admitted a request with an unknown Host or Origin");
      if (refusal->status != 403) return augur::fail("refusal is not 403");
      return hostOk && originOk ? augur::fail("refused a request with an allowed Host and Origin") : augur::pass();
    });
}  // namespace contracts
