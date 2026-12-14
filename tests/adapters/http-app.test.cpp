// Port of the TS http-app test. Not ported (Web UI, cpp-conventions.md): "renders the project graph
// page with the Cf Flow state as reported, not enabled" and "escapes user text in the page".
#include <doctest/doctest.h>

#include "adapters/http/create-app.hpp"
#include "adapters/http/http-types.hpp"
#include "shared/js-json.hpp"
#include "support/fixtures.hpp"
#include "support/seed.hpp"

using namespace conflux;
using namespace conflux::testing;
using namespace conflux::adapters::http;

namespace {

HttpRequest req(const std::string& method, const std::string& path, const std::optional<std::string>& body = std::nullopt,
                const Headers& headers = {}) {
  const auto target = parseRequestTarget(path);
  HttpRequest r;
  r.method = method;
  r.path = target.path;
  r.query = target.query;
  r.headers = {{"content-type", "application/json"}};
  for (const auto& [k, v] : headers) r.headers[k] = v;
  r.body = body.value_or("");
  return r;
}

HttpRequest req(const std::string& method, const std::string& path, const Json& body, const Headers& headers = {}) {
  return req(method, path, std::optional<std::string>(jsJsonStringify(body)), headers);
}

}  // namespace

TEST_SUITE("http app") {
  TEST_CASE("hook intake needs the shared token") {
    auto [deps, gateways, db] = testDeps();
    const auto s = seedProject(deps);
    const Router app = createApp(deps);
    const Json event{{"dedupeKey", "k"}, {"projectCode", "KD"}, {"variantId", s.variant.id}, {"commit", COMMIT_A}, {"seq", 1}, {"state", "running"}};
    CHECK(app.handle(req("POST", "/api/hooks/build-events", event)).status == 401);
    CHECK(app.handle(req("POST", "/api/hooks/build-events", event, {{"authorization", "Bearer " + HOOK_TOKEN}})).status == 200);
  }

  TEST_CASE("deploy API denies callers Cc cannot verify") {
    auto [deps, gateways, db] = testDeps();
    seedProject(deps);
    const Router app = createApp(deps);
    const auto res = app.handle(req("POST", "/api/projects/KD/deployments",
                                    Json{{"artifactId", "a"}, {"environment", "staging"}, {"confirmArtifactId", "a"}, {"confirmEnvironment", "staging"}}));
    CHECK(res.status == 503);
  }

  TEST_CASE("bad JSON is a 400, unknown routes a 404") {
    auto [deps, gateways, db] = testDeps();
    seedProject(deps);
    const Router app = createApp(deps);
    CHECK(app.handle(req("POST", "/api/projects/KD/tides", std::optional<std::string>("{"))).status == 400);
    CHECK(app.handle(req("GET", "/nope")).status == 404);
  }

  // C++-only: the Web UI is not ported, so its pages are unknown routes here.
  TEST_CASE("serves no HTML pages") {
    auto [deps, gateways, db] = testDeps();
    const auto s = seedProject(deps);
    const Router app = createApp(deps);
    for (const auto& path : {std::string("/"), "/projects/KD?variant=" + s.variant.id, std::string("/projects/KD/top-rated")}) {
      CAPTURE(path);
      const auto res = app.handle(req("GET", path));
      CHECK(res.status == 404);
      CHECK(res.body == R"({"error":"not_found"})");
    }
    CHECK(app.handle(req("POST", "/projects/KD/tides", std::optional<std::string>("slug=x&title=x&concept=x"))).status == 404);
  }
}
