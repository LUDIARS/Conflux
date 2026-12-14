// Port of the TS tide-api test. The Web UI assertions of two cases are not ported (cpp-conventions.md):
// in "shows tide status in the tide list, overview and Web UI, treating legacy rows as open" the
// `/projects/KD?variant=…&view=detail` page checks, and in "lists top-rated variants over HTTP and
// on their own page" the `/projects/KD/top-rated` page checks. Their JSON API parts are kept.
#include <doctest/doctest.h>

#include <algorithm>
#include <regex>

#include "adapters/http/create-app.hpp"
#include "adapters/http/http-types.hpp"
#include "cc-management-feed/application/signal-use-cases.hpp"
#include "evolution-streams/application/flow-use-cases.hpp"
#include "play-feedback/application/feedback-use-cases.hpp"
#include "shared/js-json.hpp"
#include "support/fixtures.hpp"
#include "support/seed.hpp"

using namespace conflux;
using namespace conflux::testing;
using namespace conflux::adapters::http;

namespace {

std::string closePath(const std::string& slug, const std::string& code = "KD") { return "/api/projects/" + code + "/tides/" + slug + "/close"; }
const Json CLOSURE{{"reason", "試遊で手応えが無い"}, {"origin", "ai"}, {"closedBy", "calliope"}};

HttpRequest request(const std::string& method, const std::string& path, const std::optional<Json>& body = std::nullopt,
                    const std::string& token = HOOK_TOKEN, const std::string& query = "") {
  HttpRequest r;
  r.method = method;
  r.path = path;
  r.query = UrlSearchParams(query);
  if (!token.empty()) r.headers["authorization"] = "Bearer " + token;
  r.body = body ? jsJsonStringify(*body) : "";
  return r;
}

Json with(Json base, const Json& changes) {
  for (auto it = changes.begin(); it != changes.end(); ++it) base[it.key()] = it.value();
  return base;
}

}  // namespace

TEST_SUITE("tide api") {
  TEST_CASE("protects tide closing with the hook token") {
    auto [deps, gateways, db] = testDeps();
    seedProject(deps);
    const Router app = createApp(deps);
    CHECK(app.handle(request("POST", closePath("rush"), CLOSURE, "")).status == 401);
    CHECK(app.handle(request("POST", closePath("rush"), CLOSURE, "wrong")).status == 401);
    auto closed = deps;
    closed.hookToken.reset();
    CHECK(createApp(closed).handle(request("POST", closePath("rush"), CLOSURE)).status == 503);
    CHECK(deps.tides->listByProject("KD").at(0).status == evolution_streams::TideStatus::Open);
  }

  TEST_CASE("closes a tide once, keeps the first closure and notifies Cc once") {
    auto [deps, gateways, db] = testDeps();
    const auto seeded = seedProject(deps);
    const Router app = createApp(deps);
    const auto first = app.handle(request("POST", closePath("rush"), CLOSURE));
    CHECK(first.status == 200);
    const Json body = Json::parse(first.body);
    CHECK(body["alreadyClosed"] == false);
    CHECK(body["tide"]["status"] == "closed");
    Json closure = body["closure"];
    closure.erase("closedAt");
    CHECK(closure == CLOSURE);

    const auto again = app.handle(request("POST", closePath("rush"), Json{{"reason", "別の理由"}, {"origin", "human"}, {"closedBy", "director"}}));
    CHECK(again.status == 200);
    CHECK(Json::parse(again.body)["alreadyClosed"] == true);
    CHECK(Json::parse(again.body)["closure"] == body["closure"]);
    CHECK(Json(*deps.tides->get(seeded.tide.id)->closure) == body["closure"]);

    cc_management_feed::deliverDueSignals(deps);
    std::vector<cc_management_feed::ManagementSignal> sent;
    for (const auto& s : gateways->calls.management) {
      if (s.kind == cc_management_feed::SignalKind::TideClosed) sent.push_back(s);
    }
    REQUIRE(sent.size() == 1);
    CHECK(sent[0].eventKey == "cf:tide-closed:" + seeded.tide.id);
    CHECK(sent[0].targetKey == "tide/" + seeded.tide.id);
    CHECK(sent[0].origin == cc_management_feed::SignalOrigin::Ai);
    CHECK(std::regex_search(sent[0].summary, std::regex("速攻.*試遊で手応えが無い")));
  }

  TEST_CASE("answers 404 for unknown tides or projects and 400 for reserved slugs or bad bodies") {
    auto [deps, gateways, db] = testDeps();
    seedProject(deps);
    const Router app = createApp(deps);
    auto status = [&](const std::string& path, const Json& body) {
      const auto response = app.handle(request("POST", path, body));
      return std::pair<int, std::string>{response.status, Json::parse(response.body)["error"].get<std::string>()};
    };
    using P = std::pair<int, std::string>;
    CHECK(status(closePath("nothing"), CLOSURE) == P{404, "tide_not_found"});
    CHECK(status(closePath("rush", "XX"), CLOSURE) == P{404, "project_not_found"});
    CHECK(status(closePath("main"), CLOSURE) == P{400, "bad_request"});
    CHECK(status(closePath("Bad_Slug"), CLOSURE) == P{400, "bad_request"});
    CHECK(status(closePath("rush"), with(CLOSURE, {{"origin", "robot"}})) == P{400, "bad_request"});
    CHECK(status(closePath("rush"), with(CLOSURE, {{"reason", ""}})) == P{400, "invalid_closure"});
    CHECK(status(closePath("rush"), with(CLOSURE, {{"reason", std::string(2001, 'x')}})) == P{400, "invalid_closure"});
    CHECK(status(closePath("rush"), Json{{"reason", "r"}, {"origin", "ai"}}) == P{400, "bad_request"});
    CHECK(deps.tides->listByProject("KD").at(0).status == evolution_streams::TideStatus::Open);
  }

  TEST_CASE("refuses new proposals to a closed tide, replays old ones and frees capacity") {
    auto [deps, gateways, db] = testDeps();
    seedProject(deps);
    const Router app = createApp(deps);
    auto handle = [&](const std::string& method, const std::string& path, const std::optional<Json>& body = std::nullopt) {
      return app.handle(request(method, path, body));
    };
    CHECK(handle("PUT", "/api/projects/KD/autonomous-adoption/policy", Json{{"maxActiveVariants", 2}}).status == 200);
    const Json proposal{{"projectCode", "KD"}, {"proposalId", "di-1"}, {"title", "T"}, {"summary", "S"}, {"origin", "ai"}, {"targetTide", "rush"}};
    const auto created = handle("POST", "/api/hooks/proposals", proposal);
    CHECK(created.status == 201);
    // rush now holds the seeded variant and the proposal: capacity 2 is full.
    CHECK(handle("POST", "/api/hooks/proposals", with(proposal, {{"proposalId", "di-2"}, {"targetTide", "other"}})).status == 409);

    CHECK(handle("POST", closePath("rush"), CLOSURE).status == 200);
    const auto refused = handle("POST", "/api/hooks/proposals", with(proposal, {{"proposalId", "di-3"}}));
    CHECK(refused.status == 409);
    CHECK(Json::parse(refused.body)["error"] == "tide_closed");
    const auto replay = handle("POST", "/api/hooks/proposals", proposal);
    CHECK(replay.status == 200);
    CHECK(Json::parse(replay.body)["variant"]["id"] == Json::parse(created.body)["variant"]["id"]);

    const Json status = Json::parse(handle("GET", "/api/projects/KD/autonomous-adoption").body);
    CHECK(status["activeCount"] == 0);
    CHECK(handle("POST", "/api/hooks/proposals", with(proposal, {{"proposalId", "di-2"}, {"targetTide", "other"}})).status == 201);
  }

  TEST_CASE("shows tide status in the tide list, overview and Web UI, treating legacy rows as open") {
    auto [deps, gateways, db] = testDeps();
    const auto seeded = seedProject(deps);
    auto legacy = seeded.tide;
    legacy.id = "tide-legacy";
    legacy.slug = "legacy";
    legacy.title = "旧潮流";
    legacy.status.reset();
    deps.tides->put(legacy);
    const Router app = createApp(deps);
    CHECK(app.handle(request("POST", closePath("rush"), CLOSURE)).status == 200);

    const Json listed = Json::parse(app.handle(request("GET", "/api/projects/KD/tides", std::nullopt, "")).body);
    std::vector<std::pair<std::string, std::string>> tides;
    for (const auto& t : listed["tides"]) tides.emplace_back(t["slug"].get<std::string>(), t["status"].get<std::string>());
    CHECK(tides == std::vector<std::pair<std::string, std::string>>{{"rush", "closed"}, {"legacy", "open"}});
    CHECK(listed["tides"][0]["closure"]["reason"] == CLOSURE["reason"]);
    const Json overview = Json::parse(app.handle(request("GET", "/api/projects/KD/overview", std::nullopt, "")).body);
    std::vector<std::string> statuses;
    for (const auto& t : overview["tides"]) statuses.push_back(t["status"].get<std::string>());
    CHECK(statuses == std::vector<std::string>{"closed", "open"});
    CHECK(std::any_of(overview["graph"]["nodes"].begin(), overview["graph"]["nodes"].end(), [&](const Json& n) {
      return n["id"] == seeded.tide.id && n.contains("closed") && n["closed"] == true;
    }));
    // The Web UI page assertions of the TS case are not ported (no HTML pages in C++).
  }

  TEST_CASE("lists top-rated variants over HTTP and on their own page") {
    auto [deps, gateways, db] = testDeps();
    const auto seeded = seedProject(deps);
    const auto variantId = seeded.variant.id;
    unwrap(evolution_streams::recordRevision(deps, {"KD", variantId, "i", "", {}, {"b", COMMIT_A}}));
    const auto build = seedPlayableBuild(deps, seeded, COMMIT_A);
    auto rate = [&](double fun, double fit) {
      return play_feedback::rateVariant(deps, {"KD", variantId, build.id, "p", JsRecord<double>{{"fun", fun}, {"fit", fit}}});
    };
    unwrap(rate(5, 5));
    unwrap(rate(4, 4));
    const Router app = createApp(deps);
    auto get = [&](const std::string& query) { return app.handle(request("GET", "/api/projects/KD/variants/top-rated", std::nullopt, "", query)); };

    const Json listed = Json::parse(get("").body);
    CHECK(listed["limit"] == 20);
    CHECK(listed["minScore"] == 0.75);
    REQUIRE(listed["variants"].size() == 1);
    CHECK(listed["variants"][0]["variantId"] == variantId);
    CHECK(listed["variants"][0]["averageScore"] == 0.875);
    CHECK(listed["variants"][0]["ratingCount"] == 2);
    CHECK(listed["variants"][0]["tideSlug"] == "rush");
    CHECK(listed["variants"][0]["tideStatus"] == "open");
    CHECK(Json::parse(get("min_score=0.9").body)["variants"].size() == 0);
    const auto bad = get("limit=0");
    CHECK(bad.status == 400);
    CHECK(Json::parse(bad.body)["error"] == "invalid_query");
    CHECK(app.handle(request("GET", "/api/projects/XX/variants/top-rated", std::nullopt, "")).status == 404);
    // The `/projects/KD/top-rated` page assertions of the TS case are not ported (no HTML pages in C++).
  }
}
