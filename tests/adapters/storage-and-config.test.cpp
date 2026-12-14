// Port of the TS storage-and-config test.
#include <doctest/doctest.h>

#include <filesystem>
#include <fstream>
#include <regex>
#include <sstream>

#include "adapters/config/load-config.hpp"
#include "adapters/storage/json-file-database.hpp"
#include "evolution-streams/domain/model.hpp"
#include "shared/record-store.hpp"
#include "shared/runtime.hpp"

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

/** `mkdtemp(join(tmpdir(), 'conflux-'))`, removed when the case ends (`rm(dir, { recursive, force })`). */
struct TempDir {
  std::filesystem::path path = std::filesystem::temp_directory_path() / ("conflux-" + conflux::UuidIds().next("t"));
  TempDir() { std::filesystem::create_directories(path); }
  ~TempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }
  TempDir(const TempDir&) = delete;
  TempDir& operator=(const TempDir&) = delete;
};

conflux::evolution_streams::Tide tide() {
  conflux::evolution_streams::Tide t;
  t.id = "t1";
  t.projectCode = "KD";
  t.slug = "rush";
  t.title = "速攻";
  t.concept_ = "c";
  t.createdAt = "2026-09-18T00:00:00.000Z";
  return t;
}

}  // namespace

TEST_SUITE("json file database") {
  using conflux::adapters::JsonFileDatabase;
  using conflux::adapters::STATE_FILE;
  using conflux::evolution_streams::Tide;

  TEST_CASE("persists records and reloads them per project") {
    const TempDir dir;
    const auto db = JsonFileDatabase::open(dir.path);
    conflux::collection<Tide>(db, "tides")->put(tide());
    const auto reopened = JsonFileDatabase::open(dir.path);
    CHECK(conflux::collection<Tide>(reopened, "tides")->listByProject("KD") == std::vector<Tide>{tide()});
    CHECK(conflux::collection<Tide>(reopened, "tides")->listByProject("Mp").empty());
    std::ifstream in(dir.path / STATE_FILE, std::ios::binary);
    std::stringstream text;
    text << in.rdbuf();
    CHECK(std::regex_search(text.str(), std::regex("\"version\": 1")));
  }

  TEST_CASE("refuses a state file of an unknown format instead of starting empty") {
    const TempDir dir;
    {
      std::ofstream out(dir.path / STATE_FILE, std::ios::binary);
      out << R"({"version":99,"collections":{}})";
    }
    CHECK_THROWS_WITH(JsonFileDatabase::open(dir.path), doctest::Contains("unsupported format"));
  }
}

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
