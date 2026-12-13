#pragma once
#include <string>

#include "adapters/config/load-config.hpp"
#include "adapters/http/router.hpp"
#include "shared/json.hpp"

namespace conflux::adapters::http {

enum class CapabilityState { Configured, NotConnected };

struct HealthCapabilities {
  CapabilityState spawn = CapabilityState::NotConnected;
  CapabilityState spawnLookup = CapabilityState::NotConnected;
  CapabilityState build = CapabilityState::NotConnected;
  CapabilityState identity = CapabilityState::NotConnected;
  CapabilityState hookIntake = CapabilityState::NotConnected;
  /** Always `not_connected`: the deploy mechanism is undecided (CF-DEPLOY-001). */
  CapabilityState deploy = CapabilityState::NotConnected;
};

/**
 * `GET /health` body. `status: alive` only means the process serves HTTP. Cc reachability
 * is never probed here (`not_checked`), and each external capability reports whether its
 * route is configured at all, so an alive service is not read as "Cc connected".
 * JSON: {service:"conflux", status:"alive", startedAt, cc:{reachability:"not_checked"}, capabilities:{...}}.
 */
struct HealthReport {
  std::string startedAt;
  HealthCapabilities capabilities;
};

void to_json(Json& j, const HealthCapabilities& c);
void to_json(Json& j, const HealthReport& r);

/** (C-18) */
HealthReport describeHealth(const config::ConfluxConfig& config, const std::string& startedAt);

/** Liveness route for Excubitor's health check; the report is fixed at startup. */
Router& registerHealthRoute(Router& router, const HealthReport& report);

}  // namespace conflux::adapters::http

CONFLUX_ENUM_STRINGS(conflux::adapters::http::CapabilityState, {conflux::adapters::http::CapabilityState::Configured, "configured"},
                     {conflux::adapters::http::CapabilityState::NotConnected, "not_connected"})
