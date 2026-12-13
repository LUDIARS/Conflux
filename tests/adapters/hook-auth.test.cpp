// Port of hook-auth.test.ts. The `node server hook intake without a token` cases need the full
// app (createApp + seeded use cases) and the socket server; they are ported with those.
#include <doctest/doctest.h>

#include "adapters/config/load-config.hpp"
#include "adapters/http/hook-auth.hpp"

using namespace conflux;
using namespace conflux::adapters;
using namespace conflux::adapters::http;
using config::ConfluxMode;

namespace {

const std::string HOOK_TOKEN = "test-hook-token-0123456789abcdef0123";
const std::vector<std::string> LOOPBACK{"127.0.0.1", "::1", "::ffff:127.0.0.1"};
const std::vector<std::optional<std::string>> REMOTE{"192.168.1.20", "10.0.0.5", "::ffff:192.168.1.20", "127.0.0.2", std::nullopt};
const config::Env BASE_ENV{{"CONFLUX_DATA_DIR", "data"},
                           {"CONFLUX_HOST", "127.0.0.1"},
                           {"CONFLUX_PORT", "4350"},
                           {"CONFLUX_CC_TIMEOUT_MS", "5000"},
                           {"CONCORDIA_URL", "http://localhost:11111"}};

HttpRequest hookRequest(std::optional<std::string> remoteAddress, std::optional<std::string> authorization = std::nullopt) {
  HttpRequest req;
  req.method = "POST";
  req.path = "/api/hooks/proposals";
  if (authorization) req.headers["authorization"] = *authorization;
  req.remoteAddress = std::move(remoteAddress);
  return req;
}

/** status, or 0 for admitted. */
int statusOf(const HttpRequest& req, ConfluxMode mode, std::optional<std::string> hookToken) {
  const auto r = checkHookToken(req, HookAccess{std::move(hookToken), mode});
  return r ? r->status : 0;
}
constexpr int ADMITTED = 0;

config::Env withMode(const std::string& mode) {
  auto env = BASE_ENV;
  env["CONFLUX_MODE"] = mode;
  return env;
}

}  // namespace

TEST_SUITE("CONFLUX_MODE") {
  TEST_CASE("defaults to org and accepts solo / org") {
    CHECK(config::loadConfig(BASE_ENV).mode == ConfluxMode::Org);
    CHECK(config::loadConfig(withMode("solo")).mode == ConfluxMode::Solo);
    CHECK(config::loadConfig(withMode("org")).mode == ConfluxMode::Org);
  }

  TEST_CASE("refuses any other value at startup") {
    for (const char* value : {"SOLO", "personal", "team", "organization"}) {
      CAPTURE(value);
      CHECK_THROWS_AS(config::loadConfig(withMode(value)), config::ConfigError);
    }
  }
}

TEST_SUITE("checkHookToken in org mode") {
  TEST_CASE("keeps hook intake closed with 503 when no token is set, loopback included") {
    std::vector<std::optional<std::string>> peers(LOOPBACK.begin(), LOOPBACK.end());
    peers.insert(peers.end(), REMOTE.begin(), REMOTE.end());
    for (const auto& peer : peers) {
      CAPTURE(peer.value_or("undefined"));
      const auto res = checkHookToken(hookRequest(peer), HookAccess{std::nullopt, ConfluxMode::Org});
      REQUIRE(res);
      CHECK(res->status == 503);
      CHECK(Json::parse(res->body)["error"] == "hook_intake_not_configured");
    }
  }

  TEST_CASE("matches the Bearer token when one is set") {
    CHECK(statusOf(hookRequest("127.0.0.1"), ConfluxMode::Org, HOOK_TOKEN) == 401);
    CHECK(statusOf(hookRequest("127.0.0.1", "Bearer wrong"), ConfluxMode::Org, HOOK_TOKEN) == 401);
    CHECK(statusOf(hookRequest("127.0.0.1", "Bearer " + HOOK_TOKEN), ConfluxMode::Org, HOOK_TOKEN) == ADMITTED);
    CHECK(statusOf(hookRequest("192.168.1.20", "Bearer " + HOOK_TOKEN), ConfluxMode::Org, HOOK_TOKEN) == ADMITTED);
  }
}

TEST_SUITE("checkHookToken in solo mode") {
  TEST_CASE("admits loopback callers that send no Authorization header when no token is set") {
    for (const auto& peer : LOOPBACK) {
      CAPTURE(peer);
      CHECK(statusOf(hookRequest(peer), ConfluxMode::Solo, std::nullopt) == ADMITTED);
    }
  }

  TEST_CASE("keeps non-loopback and unknown peers closed with 503 when no token is set") {
    for (const auto& peer : REMOTE) {
      CAPTURE(peer.value_or("undefined"));
      const auto res = checkHookToken(hookRequest(peer), HookAccess{std::nullopt, ConfluxMode::Solo});
      REQUIRE(res);
      CHECK(res->status == 503);
      CHECK(Json::parse(res->body)["error"] == "hook_intake_not_configured");
    }
  }

  TEST_CASE("refuses loopback callers that send credentials when no token is set") {
    CHECK(statusOf(hookRequest("127.0.0.1", "Bearer " + HOOK_TOKEN), ConfluxMode::Solo, std::nullopt) == 401);
    CHECK(statusOf(hookRequest("::1", "Bearer anything"), ConfluxMode::Solo, std::nullopt) == 401);
  }

  TEST_CASE("requires the token even from loopback when one is set") {
    CHECK(statusOf(hookRequest("127.0.0.1"), ConfluxMode::Solo, HOOK_TOKEN) == 401);
    CHECK(statusOf(hookRequest("127.0.0.1", "Bearer wrong"), ConfluxMode::Solo, HOOK_TOKEN) == 401);
    CHECK(statusOf(hookRequest("127.0.0.1", "Bearer " + HOOK_TOKEN), ConfluxMode::Solo, HOOK_TOKEN) == ADMITTED);
  }

  // C++-only: the exact bodies the TS sent.
  TEST_CASE("refusal bodies are the TS JSON") {
    CHECK(checkHookToken(hookRequest("10.0.0.5"), HookAccess{std::nullopt, ConfluxMode::Org})->body ==
          R"({"error":"hook_intake_not_configured","message":"CONFLUX_HOOK_TOKEN が未設定のためフックを受け付けません"})");
    CHECK(checkHookToken(hookRequest("10.0.0.5"), HookAccess{std::nullopt, ConfluxMode::Solo})->body ==
          R"({"error":"hook_intake_not_configured","message":"ソロモードで CONFLUX_HOOK_TOKEN が未設定のため、この PC の中 (loopback) からのトークン無しの要求だけを受け付けます"})");
    const auto unauth = checkHookToken(hookRequest("127.0.0.1", "bearer   x"), HookAccess{HOOK_TOKEN, ConfluxMode::Org});
    CHECK(unauth->body == R"({"error":"unauthenticated"})");
    CHECK(unauth->headers.at("content-type") == "application/json; charset=utf-8");
  }
}
