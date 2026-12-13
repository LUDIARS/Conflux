// Port of the `config` part of storage-and-config.test.ts. The `json file database` cases
// need the evolution-streams Tide record and are ported with the domain model.
#include <doctest/doctest.h>

#include "adapters/config/load-config.hpp"

using namespace conflux::adapters::config;

namespace {

Env with(Env env, const std::string& key, const std::string& value) {
  env[key] = value;
  return env;
}

const Env BASE{{"CONFLUX_DATA_DIR", "data"},
               {"CONFLUX_HOST", "127.0.0.1"},
               {"CONFLUX_PORT", "4300"},
               {"CONFLUX_CC_URL", "http://127.0.0.1:11111"},
               {"CONFLUX_CC_TIMEOUT_MS", "5000"}};

}  // namespace

TEST_SUITE("config") {
  TEST_CASE("fails fast on missing required values") {
    CHECK_THROWS_AS(loadConfig(with(BASE, "CONFLUX_DATA_DIR", "")), ConfigError);
    CHECK_THROWS_AS(loadConfig(with(BASE, "CONFLUX_PORT", "x")), ConfigError);
  }

  TEST_CASE("keeps undefined Cc routes undefined rather than guessing") {
    const auto c = loadConfig(BASE);
    CHECK_FALSE(c.ccSpawnPath.has_value());
    CHECK_FALSE(c.ccBuildPath.has_value());
    CHECK_FALSE(c.hookToken.has_value());
    CHECK_THROWS_AS(loadConfig(with(BASE, "CONFLUX_CC_BUILD_PATH", "no-slash")), ConfigError);
    CHECK_THROWS_AS(loadConfig(with(BASE, "CONFLUX_HOOK_TOKEN", "short")), ConfigError);
  }

  // C++-only: the JS conversions the TS relied on implicitly.
  TEST_CASE("integers follow Number() and the error messages are the TS ones") {
    CHECK(loadConfig(with(BASE, "CONFLUX_PORT", " 4300.0 ")).port == 4300);
    CHECK(loadConfig(with(BASE, "CONFLUX_PORT", "0x10CC")).port == 4300);
    CHECK(loadConfig(with(BASE, "CONFLUX_PORT", "43e2")).port == 4300);
    CHECK_THROWS_WITH_AS(loadConfig(with(BASE, "CONFLUX_PORT", "4300.5")), "CONFLUX_PORT must be an integer in 1..65535", ConfigError);
    CHECK_THROWS_WITH_AS(loadConfig(with(BASE, "CONFLUX_CC_TIMEOUT_MS", "99")), "CONFLUX_CC_TIMEOUT_MS must be an integer in 100..120000",
                         ConfigError);
    CHECK_THROWS_WITH_AS(loadConfig(with(BASE, "CONFLUX_DATA_DIR", " \t")), "CONFLUX_DATA_DIR is required", ConfigError);
    CHECK_THROWS_WITH_AS(loadConfig(with(BASE, "CONFLUX_CC_BUILD_PATH", "x")), "CONFLUX_CC_BUILD_PATH must start with '/'", ConfigError);
    // String#length counts UTF-16 units: 11 kana are 33 bytes but 11 characters.
    CHECK_THROWS_AS(loadConfig(with(BASE, "CONFLUX_HOOK_TOKEN", "あいうえおかきくけこさ")), ConfigError);
    CHECK(loadConfig(with(BASE, "CONFLUX_HOOK_TOKEN", std::string(32, 'x'))).hookToken == std::string(32, 'x'));
  }

  TEST_CASE("management events path defaults, can be overridden and turned off") {
    CHECK(loadConfig(BASE).ccManagementEventsPath == std::string(DEFAULT_MANAGEMENT_EVENTS_PATH));
    CHECK(loadConfig(with(BASE, "CONFLUX_CC_MANAGEMENT_EVENTS_PATH", "/v2/x")).ccManagementEventsPath == std::string("/v2/x"));
    CHECK_FALSE(loadConfig(with(BASE, "CONFLUX_CC_MANAGEMENT_EVENTS_PATH", " off ")).ccManagementEventsPath.has_value());
    CHECK_THROWS_AS(loadConfig(with(BASE, "CONFLUX_CC_MANAGEMENT_EVENTS_PATH", "v2")), ConfigError);
  }
}
