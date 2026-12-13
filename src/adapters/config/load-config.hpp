#pragma once
/**
 * Runtime configuration from environment variables. Required values fail fast; optional
 * Cc routes that Cc has not defined yet stay undefined and their adapters report
 * "not connected" instead of guessing a path.
 */
#include <optional>
#include <stdexcept>
#include <string>

#include "adapters/config/cc-url.hpp"
#include "adapters/config/web-access.hpp"
#include "shared/json.hpp"

namespace conflux::adapters::config {

/**
 * Operating mode (neco 2026-12-13). `solo` = personal product on this PC: hook intake may
 * run without a token for loopback callers. `org` = API keys / tokens are required.
 */
enum class ConfluxMode { Solo, Org };

struct ConfluxConfig {
  ConfluxMode mode = ConfluxMode::Org;
  std::string dataDir;
  std::string host;
  int port = 0;
  std::string ccBaseUrl;
  int ccTimeoutMs = 0;
  std::optional<std::string> ccSpawnPath;
  std::optional<std::string> ccSpawnLookupPath;
  std::optional<std::string> ccBuildPath;
  std::optional<std::string> ccIdentityPath;
  std::optional<std::string> hookToken;
  /**
   * Cc CDGD management feed route (deployed with Cc PR #2218). Defaults to the
   * confirmed Cc path; `off` disables sending and leaves queued entries pending.
   */
  std::optional<std::string> ccManagementEventsPath;
  /** Host / Origin values the Web entrance accepts. */
  WebAccess access;
};

class ConfigError : public std::runtime_error {
 public:
  using std::runtime_error::runtime_error;
};

/** Confirmed Cc route for the CDGD management feed (Cc spec/feature/cdgd-management.md CC-MGMT-02). */
inline constexpr const char* DEFAULT_MANAGEMENT_EVENTS_PATH = "/v1/management/events";

/** Throws ConfigError (CcUrlError / WebAccessError are re-raised as ConfigError with the same message). */
ConfluxConfig loadConfig(const Env& env);

}  // namespace conflux::adapters::config

CONFLUX_ENUM_STRINGS(conflux::adapters::config::ConfluxMode, {conflux::adapters::config::ConfluxMode::Solo, "solo"},
                     {conflux::adapters::config::ConfluxMode::Org, "org"})
