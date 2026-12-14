#pragma once
#include <optional>
#include <string>
#include <utility>

#include "adapters/http/health.hpp"
#include "augur/contract_runtime.hpp"

/** C-18: health reports liveness only; unconfigured Cc routes stay not_connected and Cc is not claimed reachable. */
namespace contracts {
inline const auto describe_health_checks = augur::post_only(
    [](const conflux::adapters::http::HealthReport& report, const conflux::adapters::config::ConfluxConfig& config,
       const std::string&) -> augur::Verdict {
      using conflux::adapters::http::CapabilityState;
      const conflux::Json body = report;  // the `GET /health` body, as JSON.stringify(report) sees it
      if (body.value("status", "") != "alive" || !body.contains("cc") || body["cc"].value("reachability", "") != "not_checked") {
        return augur::fail("health claims more than liveness");
      }
      const std::pair<const std::optional<std::string>*, CapabilityState> routes[] = {
          {&config.ccSpawnPath, report.capabilities.spawn},       {&config.ccSpawnLookupPath, report.capabilities.spawnLookup},
          {&config.ccBuildPath, report.capabilities.build},       {&config.ccIdentityPath, report.capabilities.identity},
          {&config.hookToken, report.capabilities.hookIntake},
      };
      for (const auto& [value, state] : routes) {
        const bool configured = *value && !(*value)->empty();
        if (state != (configured ? CapabilityState::Configured : CapabilityState::NotConnected)) {
          return augur::fail("capability state does not follow its configuration");
        }
      }
      if (report.capabilities.deploy != CapabilityState::NotConnected) return augur::fail("deploy reported as connected");
      const std::string text = body.dump();
      if (text.find(config.ccBaseUrl) != std::string::npos ||
          (config.hookToken && !config.hookToken->empty() && text.find(*config.hookToken) != std::string::npos)) {
        return augur::fail("health exposes Cc URL or hook token");
      }
      return augur::pass();
    });
}  // namespace contracts
