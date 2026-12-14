#include "adapters/config/load-config.hpp"

#include <cmath>

#include "adapters/js-semantics.hpp"
#include "shared/js-number.hpp"
#include "shared/text.hpp"

namespace conflux::adapters::config {

namespace {

std::optional<std::string> raw(const Env& env, const std::string& key) {
  auto it = env.find(key);
  if (it == env.end()) return std::nullopt;
  return it->second;
}

std::string required(const Env& env, const std::string& key) {
  const std::string v = jsTrim(raw(env, key).value_or(""));
  if (v.empty()) throw ConfigError(key + " is required");
  return v;
}

std::optional<std::string> optional(const Env& env, const std::string& key) {
  std::string v = jsTrim(raw(env, key).value_or(""));
  if (v.empty()) return std::nullopt;
  return v;
}

std::optional<std::string> routePath(const Env& env, const std::string& key) {
  auto v = optional(env, key);
  if (v && v->front() != '/') throw ConfigError(key + " must start with '/'");
  return v;
}

int integer(const Env& env, const std::string& key, int min, int max) {
  const double n = jsStringToNumber(required(env, key));
  if (!std::isfinite(n) || std::floor(n) != n || n < min || n > max) {
    throw ConfigError(key + " must be an integer in " + std::to_string(min) + ".." + std::to_string(max));
  }
  return static_cast<int>(n);
}

/** Conflux has no public entrance; it listens on loopback only. */
std::string loopbackHost(const Env& env) {
  std::string host = required(env, "CONFLUX_HOST");
  if (host != "127.0.0.1" && host != "::1" && host != "localhost") {
    throw ConfigError("CONFLUX_HOST must be a loopback address (127.0.0.1, ::1 or localhost)");
  }
  return host;
}

/** Re-raises the helpers' validation errors as ConfigError so startup reports one kind. */
template <class F>
auto asConfigError(F&& read) -> decltype(read()) {
  try {
    return read();
  } catch (const CcUrlError& e) {
    throw ConfigError(e.what());
  } catch (const WebAccessError& e) {
    throw ConfigError(e.what());
  }
}

ConfluxMode operatingMode(const Env& env) {
  const std::string v = optional(env, "CONFLUX_MODE").value_or("org");
  if (v == "solo") return ConfluxMode::Solo;
  if (v == "org") return ConfluxMode::Org;
  throw ConfigError("CONFLUX_MODE must be solo or org");
}

}  // namespace

ConfluxConfig loadConfig(const Env& env) {
  ConfluxConfig c;
  c.mode = operatingMode(env);
  c.ccBaseUrl = asConfigError([&] { return resolveCcBaseUrl(env); });
  c.port = integer(env, "CONFLUX_PORT", 1, 65535);
  c.ccSpawnPath = routePath(env, "CONFLUX_CC_SPAWN_PATH");
  c.ccSpawnLookupPath = routePath(env, "CONFLUX_CC_SPAWN_LOOKUP_PATH");
  c.ccBuildPath = routePath(env, "CONFLUX_CC_BUILD_PATH");
  c.ccIdentityPath = routePath(env, "CONFLUX_CC_IDENTITY_PATH");
  if (optional(env, "CONFLUX_CC_MANAGEMENT_EVENTS_PATH") != std::optional<std::string>("off")) {
    c.ccManagementEventsPath = routePath(env, "CONFLUX_CC_MANAGEMENT_EVENTS_PATH").value_or(DEFAULT_MANAGEMENT_EVENTS_PATH);
  }
  c.hookToken = optional(env, "CONFLUX_HOOK_TOKEN");
  // String#length counts UTF-16 code units.
  if (c.hookToken && utf16Length(*c.hookToken) < 32) throw ConfigError("CONFLUX_HOOK_TOKEN must be at least 32 characters");
  c.dataDir = required(env, "CONFLUX_DATA_DIR");
  c.host = loopbackHost(env);
  c.ccTimeoutMs = integer(env, "CONFLUX_CC_TIMEOUT_MS", 100, 120000);
  c.access = asConfigError([&] { return buildWebAccess(c.port, raw(env, "LUDIARS_ALLOWED_HOSTS"), raw(env, "CONFLUX_VIEWER_ORIGINS")); });
  return c;
}

}  // namespace conflux::adapters::config
