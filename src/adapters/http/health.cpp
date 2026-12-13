#include "adapters/http/health.hpp"

#include "adapters/http/responses.hpp"

namespace conflux::adapters::http {

void to_json(Json& j, const HealthCapabilities& c) {
  j = Json{{"spawn", c.spawn}, {"spawnLookup", c.spawnLookup}, {"build", c.build}, {"identity", c.identity}, {"hookIntake", c.hookIntake}, {"deploy", c.deploy}};
}

void to_json(Json& j, const HealthReport& r) {
  j = Json{{"service", "conflux"}, {"status", "alive"}, {"startedAt", r.startedAt}, {"cc", Json{{"reachability", "not_checked"}}}, {"capabilities", r.capabilities}};
}

namespace {

CapabilityState state(const std::optional<std::string>& value) {
  return value && !value->empty() ? CapabilityState::Configured : CapabilityState::NotConnected;
}

}  // namespace

HealthReport describeHealth(const config::ConfluxConfig& config, const std::string& startedAt) {
  HealthReport r;
  r.startedAt = startedAt;
  r.capabilities.spawn = state(config.ccSpawnPath);
  r.capabilities.spawnLookup = state(config.ccSpawnLookupPath);
  r.capabilities.build = state(config.ccBuildPath);
  r.capabilities.identity = state(config.ccIdentityPath);
  r.capabilities.hookIntake = state(config.hookToken);
  r.capabilities.deploy = CapabilityState::NotConnected;
  return r;
}

Router& registerHealthRoute(Router& router, const HealthReport& report) {
  const Json body = report;
  return router.add("GET", "/health", [body](const HttpRequest&, const RouteParams&) { return jsonResponse(200, body); });
}

}  // namespace conflux::adapters::http
