// Port of the TS service-operation test. The contract post-conditions (contracts/*.contract.hpp) are
// checked by local equivalents below. `node server admission` runs the same pipeline the socket
// server runs (guard, then router) without a socket; the real-socket case belongs with the
// Portus-based server.
#include <doctest/doctest.h>

#include "adapters/config/cc-url.hpp"
#include "adapters/config/load-config.hpp"
#include "adapters/config/web-access.hpp"
#include "adapters/http/health.hpp"
#include "adapters/http/host-origin-guard.hpp"
#include "adapters/http/router.hpp"

using namespace conflux;
using namespace conflux::adapters;
using namespace conflux::adapters::config;
using namespace conflux::adapters::http;

namespace {

const Env BASE{{"CONFLUX_DATA_DIR", "data"}, {"CONFLUX_HOST", "127.0.0.1"}, {"CONFLUX_PORT", "4350"}, {"CONFLUX_CC_TIMEOUT_MS", "5000"}};
const std::string CC = "http://localhost:11111";

Env with(Env env, std::initializer_list<std::pair<const std::string, std::string>> extra) {
  for (const auto& [k, v] : extra) env[k] = v;
  return env;
}

/** contracts/resolve-cc-base-url.contract.hpp (C-16). */
std::string resolveCcBaseUrlPost(const std::string& url, const Env& env) {
  auto get = [&](const char* k) { auto it = env.find(k); return it == env.end() ? std::string() : it->second; };
  const std::string explicitUrl = get("CONFLUX_CC_URL");
  std::string source = !explicitUrl.empty() ? explicitUrl : get("CONCORDIA_URL");
  if (source.empty()) return "resolved a Cc URL although neither CONFLUX_CC_URL nor CONCORDIA_URL is set";
  while (!source.empty() && source.back() == '/') source.pop_back();
  if (url != source) return !explicitUrl.empty() ? "CONFLUX_CC_URL did not take precedence" : "CONCORDIA_URL was not used";
  if (url.rfind("http://", 0) != 0 && url.rfind("https://", 0) != 0) return "resolved a non-http(s) Cc URL";
  return "true";
}

/** contracts/admit-web-request.contract.hpp (C-17). */
std::string admitWebRequestPost(const std::optional<HttpResponse>& refusal, const Headers& headers, const WebAccess& access) {
  const auto host = headers.find("host");
  const bool hostOk = matchesHost(host == headers.end() ? std::nullopt : std::optional<std::string>(host->second), access.hosts);
  const auto origin = headers.find("origin");
  const bool originOk = origin == headers.end() || access.origins.count(origin->second) > 0;
  if (!refusal) return hostOk && originOk ? "true" : "admitted a request with an unknown Host or Origin";
  if (refusal->status != 403) return "refusal is not 403";
  return hostOk && originOk ? "refused a request with an allowed Host and Origin" : "true";
}

/** contracts/describe-health.contract.hpp (C-18). */
std::string describeHealthPost(const HealthReport& report, const ConfluxConfig& config) {
  const Json j = report;
  if (j["status"] != "alive" || j["cc"]["reachability"] != "not_checked") return "health claims more than liveness";
  const std::pair<std::optional<std::string>, CapabilityState> routes[] = {
      {config.ccSpawnPath, report.capabilities.spawn},       {config.ccSpawnLookupPath, report.capabilities.spawnLookup},
      {config.ccBuildPath, report.capabilities.build},       {config.ccIdentityPath, report.capabilities.identity},
      {config.hookToken, report.capabilities.hookIntake},
  };
  for (const auto& [value, state] : routes) {
    if (state != (value && !value->empty() ? CapabilityState::Configured : CapabilityState::NotConnected)) {
      return "capability state does not follow its configuration";
    }
  }
  if (report.capabilities.deploy != CapabilityState::NotConnected) return "deploy reported as connected";
  const std::string text = j.dump();
  if (text.find(config.ccBaseUrl) != std::string::npos || (config.hookToken && text.find(*config.hookToken) != std::string::npos)) {
    return "health exposes Cc URL or hook token";
  }
  return "true";
}

}  // namespace

TEST_SUITE("Cc URL resolution (C-16)") {
  TEST_CASE("uses the Excubitor-injected CONCORDIA_URL when CONFLUX_CC_URL is absent") {
    const auto env = with(BASE, {{"CONCORDIA_URL", CC}});
    const auto url = resolveCcBaseUrl(env);
    CHECK(url == CC);
    CHECK(resolveCcBaseUrlPost(url, env) == "true");
    CHECK(loadConfig(env).ccBaseUrl == CC);
  }

  TEST_CASE("prefers an explicit CONFLUX_CC_URL over CONCORDIA_URL") {
    const auto env = with(BASE, {{"CONFLUX_CC_URL", "http://127.0.0.1:12000/"}, {"CONCORDIA_URL", CC}});
    const auto url = resolveCcBaseUrl(env);
    CHECK(url == "http://127.0.0.1:12000");
    CHECK(resolveCcBaseUrlPost(url, env) == "true");
  }

  TEST_CASE("fails fast when neither is set or the value is not http(s)") {
    CHECK_THROWS_AS(loadConfig(BASE), ConfigError);
    CHECK_THROWS_AS(loadConfig(with(BASE, {{"CONCORDIA_URL", "redis://127.0.0.1:6379"}})), ConfigError);
    CHECK_THROWS_AS(loadConfig(with(BASE, {{"CONFLUX_CC_URL", "   "}, {"CONCORDIA_URL", ""}})), ConfigError);
    // C++-only: the messages are the TS ones.
    CHECK_THROWS_WITH(loadConfig(BASE), "CONFLUX_CC_URL or the Excubitor-injected CONCORDIA_URL is required");
    CHECK_THROWS_WITH(loadConfig(with(BASE, {{"CONCORDIA_URL", "redis://x"}})), "CONCORDIA_URL must be an http(s) URL");
    CHECK_THROWS_WITH(loadConfig(with(BASE, {{"CONFLUX_CC_URL", "http:///x"}})), "CONFLUX_CC_URL must be an http(s) URL");
  }
}

TEST_SUITE("loopback listening and web access config") {
  TEST_CASE("refuses a non-loopback listen host") {
    CHECK_THROWS_AS(loadConfig(with(BASE, {{"CONCORDIA_URL", CC}, {"CONFLUX_HOST", "0.0.0.0"}})), ConfigError);
    CHECK(loadConfig(with(BASE, {{"CONCORDIA_URL", CC}, {"CONFLUX_HOST", "localhost"}})).host == "localhost");
  }

  TEST_CASE("accepts the own loopback authorities and LUDIARS_ALLOWED_HOSTS") {
    const auto access = loadConfig(with(BASE, {{"CONCORDIA_URL", CC}, {"LUDIARS_ALLOWED_HOSTS", " .Example.test ,box.local "}})).access;
    CHECK(access.hosts.count("127.0.0.1:4350"));
    CHECK(access.hosts.count("localhost:4350"));
    CHECK(access.hosts.count(".example.test"));
    CHECK(access.origins.count("http://127.0.0.1:4350"));
    CHECK_MESSAGE(!access.origins.count("https://example.test"), "a Host domain allowance is not an Origin allowance");
  }

  TEST_CASE("rejects malformed allowed hosts and viewer origins instead of widening access") {
    for (const char* bad : {"*", "http://x.test", "user@x.test", "x.test/path"}) {
      CAPTURE(bad);
      CHECK_THROWS(parseAllowedHosts(std::string(bad)));
      CHECK_THROWS_AS(loadConfig(with(BASE, {{"CONCORDIA_URL", CC}, {"LUDIARS_ALLOWED_HOSTS", bad}})), ConfigError);
    }
    CHECK_THROWS_AS(loadConfig(with(BASE, {{"CONCORDIA_URL", CC}, {"CONFLUX_VIEWER_ORIGINS", "http://127.0.0.1:17334/app"}})), ConfigError);
    CHECK(loadConfig(with(BASE, {{"CONCORDIA_URL", CC}, {"CONFLUX_VIEWER_ORIGINS", "http://127.0.0.1:17334"}})).access.origins.count("http://127.0.0.1:17334"));
  }

  // C++-only: `new URL(entry).origin === entry` without a JS URL parser.
  TEST_CASE("viewer origins must be their own canonical origin") {
    CHECK(parseOrigins("K", std::string("https://viewer.test, http://[::1]:8080")) == std::vector<std::string>{"https://viewer.test", "http://[::1]:8080"});
    for (const char* notExact : {"https://viewer.test/", "HTTP://x.test", "http://X.test", "http://x.test:80", "https://x.test:0443", "ftp://x.test",
                                 "http://u@x.test", "http://[0:0::1]:8080"}) {
      CAPTURE(notExact);
      CHECK_THROWS_WITH(parseOrigins("K", std::string(notExact)), "K entries must be exact http(s) origins");
    }
    for (const char* invalid : {"x.test", "http://", "http://x.test:99999", "http://[::1", "http://a b"}) {
      CAPTURE(invalid);
      CHECK_THROWS_WITH(parseOrigins("K", std::string(invalid)), "K contains an invalid origin");
    }
  }
}

TEST_SUITE("Host / Origin guard (C-17)") {
  const auto access = buildWebAccess(4350, std::string(".example.test"), std::nullopt);

  TEST_CASE("matches the leading-dot domain and its subdomains only") {
    CHECK(matchesHost(std::string("example.test"), access.hosts));
    CHECK(matchesHost(std::string("a.example.test:443"), access.hosts));
    CHECK_FALSE(matchesHost(std::string("badexample.test"), access.hosts));
    CHECK_FALSE(matchesHost(std::string("example.test.evil.test"), access.hosts));
    CHECK_FALSE(matchesHost(std::string("127.0.0.1:9999"), access.hosts));
    CHECK_FALSE(matchesHost(std::nullopt, access.hosts));
  }

  TEST_CASE("host / origin cases → status") {
    const std::vector<std::pair<Headers, int>> cases{
        {{{"host", "127.0.0.1:4350"}}, 0},
        {{{"host", "localhost:4350"}, {"origin", "http://localhost:4350"}}, 0},
        {{{"host", "evil.test"}}, 403},
        {{{"host", "localhost:4350"}, {"origin", "https://evil.test"}}, 403},
        {{{"host", "localhost:4350"}, {"origin", "https://a.example.test"}}, 403},
        {{}, 403},
    };
    for (const auto& [headers, status] : cases) {
      CAPTURE(Json(headers).dump());
      const auto refusal = admitWebRequest(headers, access);
      CHECK((refusal ? refusal->status : 0) == status);
      CHECK(admitWebRequestPost(refusal, headers, access) == "true");
    }
  }

  // C++-only: WHATWG host parsing the TS got from `new URL`.
  TEST_CASE("hostnames are canonicalised the way new URL does") {
    const auto loop = buildWebAccess(4350, std::string("127.0.0.1,box.local"), std::nullopt);
    CHECK(matchesHost(std::string("[::1]:4350"), loop.hosts));
    CHECK(matchesHost(std::string("[::1]:4350"), access.hosts));
    CHECK_FALSE(matchesHost(std::string("[0::1]:4350"), access.hosts));  // exact authority only
    CHECK(matchesHost(std::string("0x7f.1"), loop.hosts));                // hostname 127.0.0.1
    CHECK(matchesHost(std::string("2130706433:1"), loop.hosts));
    CHECK(matchesHost(std::string("BOX.local:99"), loop.hosts));
    CHECK(matchesHost(std::string("LOCALHOST:4350"), loop.hosts));
    CHECK_FALSE(matchesHost(std::string("box.local:99999"), loop.hosts));
    CHECK_FALSE(matchesHost(std::string("box.local:x"), loop.hosts));
    CHECK_FALSE(matchesHost(std::string("foo.123"), loop.hosts));
    CHECK_FALSE(matchesHost(std::string(":4350"), loop.hosts));
    CHECK_FALSE(matchesHost(std::string("box.local, evil.test"), loop.hosts));
    CHECK_FALSE(matchesHost(std::string("b\xC3\xB6x.local"), loop.hosts));
    CHECK_FALSE(matchesHost(std::string(""), loop.hosts));
    const auto refusal = admitWebRequest({{"host", "evil.test"}}, access);
    CHECK(refusal->body == R"({"error":"host_not_allowed"})");
    CHECK(admitWebRequest({{"host", "localhost:4350"}, {"origin", "null"}}, access)->body == R"({"error":"origin_not_allowed"})");
  }
}

TEST_SUITE("health (C-18)") {
  TEST_CASE("reports liveness without claiming Cc is connected") {
    const auto config = loadConfig(with(BASE, {{"CONCORDIA_URL", CC}}));
    const auto report = describeHealth(config, "2026-09-18T00:00:00.000Z");
    const Json j = report;
    CHECK(j["status"] == "alive");
    CHECK(j["cc"]["reachability"] == "not_checked");
    CHECK(j["capabilities"] == Json{{"spawn", "not_connected"}, {"spawnLookup", "not_connected"}, {"build", "not_connected"},
                                    {"identity", "not_connected"}, {"hookIntake", "not_connected"}, {"deploy", "not_connected"}});
    CHECK(describeHealthPost(report, config) == "true");
    CHECK(j.dump() ==
          R"({"service":"conflux","status":"alive","startedAt":"2026-09-18T00:00:00.000Z","cc":{"reachability":"not_checked"},"capabilities":{"spawn":"not_connected","spawnLookup":"not_connected","build":"not_connected","identity":"not_connected","hookIntake":"not_connected","deploy":"not_connected"}})");
  }

  TEST_CASE("marks only configured routes as configured and never echoes the hook token") {
    const std::string token(40, 'x');
    const auto config = loadConfig(with(BASE, {{"CONCORDIA_URL", CC}, {"CONFLUX_CC_BUILD_PATH", "/v1/cf/builds"}, {"CONFLUX_HOOK_TOKEN", token}}));
    const auto report = describeHealth(config, "2026-09-18T00:00:00.000Z");
    CHECK(report.capabilities.build == CapabilityState::Configured);
    CHECK(report.capabilities.hookIntake == CapabilityState::Configured);
    CHECK(report.capabilities.spawn == CapabilityState::NotConnected);
    CHECK(Json(report).dump().find(token) == std::string::npos);
    CHECK(describeHealthPost(report, config) == "true");
  }
}

TEST_SUITE("node server admission") {
  TEST_CASE("serves /health to an allowed Host and refuses an unknown Host before routing") {
    const auto config = loadConfig(with(BASE, {{"CONCORDIA_URL", CC}, {"CONFLUX_PORT", "4350"}}));
    Router router;
    registerHealthRoute(router, describeHealth(config, "2026-09-18T00:00:00.000Z"));
    auto serve = [&](const Headers& headers) {
      if (auto refusal = admitWebRequest(headers, config.access)) return *refusal;
      HttpRequest req;
      req.method = "GET";
      req.path = "/health";
      req.headers = headers;
      return router.handle(req);
    };
    const auto ok = serve({{"host", "127.0.0.1:4350"}});
    CHECK(ok.status == 200);
    CHECK(Json::parse(ok.body)["status"] == "alive");
    CHECK(serve({{"host", "rebind.evil.test"}}).status == 403);
    CHECK(serve({{"host", "127.0.0.1:4350"}, {"origin", "https://evil.test"}}).status == 403);
  }
}
