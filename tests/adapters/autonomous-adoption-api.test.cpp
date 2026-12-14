// Port of the TS autonomous-adoption-api test.
#include <doctest/doctest.h>

#include <chrono>
#include <future>
#include <regex>
#include <stdexcept>
#include <thread>

#include "adapters/http/create-app.hpp"
#include "adapters/http/http-types.hpp"
#include "cc-management-feed/application/signal-use-cases.hpp"
#include "evolution-streams/application/flow-use-cases.hpp"
#include "evolution-streams/application/project-overview.hpp"
#include "play-feedback/application/feedback-use-cases.hpp"
#include "shared/js-json.hpp"
#include "support/fixtures.hpp"
#include "support/seed.hpp"

using namespace conflux;
using namespace conflux::testing;
using namespace conflux::adapters::http;

namespace {

const std::string POLICY_PATH = "/api/projects/KD/autonomous-adoption/policy";
const std::string STATUS_PATH = "/api/projects/KD/autonomous-adoption";
const std::string PROPOSAL_PATH = "/api/hooks/proposals";
const std::string PLAYTEST_PATH = "/api/hooks/playtest-results";
std::string evaluatePath(const std::string& id) { return "/api/projects/KD/variants/" + id + "/auto-evaluate"; }
const Json PROPOSAL{{"projectCode", "KD"}, {"proposalId", "discutere-1"}, {"title", "Improve controls"}, {"summary", "Add a buffer"},
                    {"origin", "ai"}, {"evidence", {"discussion-42"}}};

HttpRequest request(const std::string& method, const std::string& path, const std::optional<Json>& body = std::nullopt,
                    const std::string& token = HOOK_TOKEN) {
  HttpRequest r;
  r.method = method;
  r.path = path;
  if (!token.empty()) r.headers["authorization"] = "Bearer " + token;
  r.body = body ? jsJsonStringify(*body) : "";
  return r;
}

Json with(Json base, const Json& changes) {
  for (auto it = changes.begin(); it != changes.end(); ++it) base[it.key()] = it.value();
  return base;
}

/** `Object.assign(Object.create(deps.signals), { put: async () => { throw new Error('outbox unavailable'); } })`. */
class BrokenOutbox final : public RecordStore<cc_management_feed::OutboxEntry> {
 public:
  explicit BrokenOutbox(std::shared_ptr<RecordStore<cc_management_feed::OutboxEntry>> inner) : inner_(std::move(inner)) {}
  std::vector<cc_management_feed::OutboxEntry> listAll() const override { return inner_->listAll(); }
  std::vector<cc_management_feed::OutboxEntry> listByProject(const std::string& code) const override { return inner_->listByProject(code); }
  std::optional<cc_management_feed::OutboxEntry> get(const std::string& id) const override { return inner_->get(id); }
  void put(const cc_management_feed::OutboxEntry&) override { throw std::runtime_error("outbox unavailable"); }

 private:
  std::shared_ptr<RecordStore<cc_management_feed::OutboxEntry>> inner_;
};

}  // namespace

TEST_SUITE("autonomous adoption api") {
  TEST_CASE("protects proposal, policy, evaluation and status routes with the existing hook token") {
    auto [deps, gateways, db] = testDeps();
    const Router app = createApp(deps);
    auto closedDeps = deps;
    closedDeps.hookToken.reset();
    const Router closed = createApp(closedDeps);
    for (const auto& [method, path] : std::vector<std::pair<std::string, std::string>>{
             {"POST", PROPOSAL_PATH}, {"PUT", POLICY_PATH}, {"POST", evaluatePath("variant")}, {"GET", STATUS_PATH}}) {
      CAPTURE(path);
      CHECK(app.handle(request(method, path, std::nullopt, "")).status == 401);
      CHECK(app.handle(request(method, path, std::nullopt, "wrong")).status == 401);
      CHECK(closed.handle(request(method, path)).status == 503);
    }
  }

  TEST_CASE("creates a tide and a variant once and serializes concurrent proposals competing for capacity") {
    auto [deps, gateways, db] = testDeps();
    const auto seeded = seedProject(deps);
    const Router app = createApp(deps);
    auto handle = [&](const std::string& method, const std::string& path, const std::optional<Json>& body = std::nullopt) {
      return app.handle(request(method, path, body));
    };
    CHECK(handle("PUT", POLICY_PATH, Json{{"maxActiveVariants", 2}}).status == 200);
    // Promise.all starts the three in order and the workspace serializer runs them one at a time;
    // KeyedSerializer is not FIFO, so the threads start a little apart to arrive in that order.
    auto f1 = std::async(std::launch::async, [&] { return handle("POST", PROPOSAL_PATH, PROPOSAL); });
    std::this_thread::sleep_for(std::chrono::milliseconds(30));
    auto f2 = std::async(std::launch::async, [&] { return handle("POST", PROPOSAL_PATH, with(PROPOSAL, {{"proposalId", "discutere-2"}, {"targetTide", "other"}})); });
    std::this_thread::sleep_for(std::chrono::milliseconds(30));
    auto f3 = std::async(std::launch::async, [&] { return handle("POST", PROPOSAL_PATH, PROPOSAL); });
    const auto first = f1.get();
    const auto overLimit = f2.get();
    const auto replay = f3.get();
    CHECK(std::vector<int>{first.status, overLimit.status, replay.status} == std::vector<int>{201, 409, 200});
    CHECK(Json::parse(overLimit.body)["error"] == "variant_capacity_reached");
    const auto& createdRes = first;
    const auto& replayRes = replay;
    const Json created = Json::parse(createdRes.body);
    CHECK(created["tide"]["slug"] == "proposals");
    CHECK(created["variant"]["proposal"] == Json{{"id", PROPOSAL["proposalId"]}, {"origin", "ai"}, {"evidence", PROPOSAL["evidence"]}});
    CHECK(Json::parse(replayRes.body)["variant"]["id"] == created["variant"]["id"]);
    std::vector<std::string> slugs;
    for (const auto& tide : deps.tides->listByProject("KD")) slugs.push_back(tide.slug);
    CHECK(slugs == std::vector<std::string>{"rush", "proposals"});

    CHECK(handle("POST", "/api/projects/KD/decisions",
                 Json{{"variantId", seeded.variant.id}, {"verdict", "declined"}, {"reason", "Review complete"}, {"decidedBy", "director"}})
              .status == 201);
    const auto retried = handle("POST", PROPOSAL_PATH, with(PROPOSAL, {{"proposalId", "discutere-2"}, {"targetTide", "rush"}}));
    CHECK(retried.status == 201);
    CHECK(Json::parse(retried.body)["tide"]["id"] == seeded.tide.id);
    const Json status = Json::parse(handle("GET", STATUS_PATH).body);
    CHECK(status["activeCount"] == 2);
    std::vector<std::string> ids;
    for (const auto& entry : status["proposals"]) ids.push_back(entry["proposalId"].get<std::string>());
    CHECK(ids == std::vector<std::string>{"discutere-1", "discutere-2"});
  }

  TEST_CASE("records auditable, idempotent automatic decisions and lets a human override them") {
    auto [deps, gateways, db] = testDeps();
    SeedOptions options;
    options.settings = workspaceInput();
    options.settings->ccProjectCode = "ENGINE";
    const auto seeded = seedProject(deps, options);
    const auto variantId = seeded.variant.id;
    const Router app = createApp(deps);
    auto handle = [&](const std::string& method, const std::string& path, const std::optional<Json>& body = std::nullopt) {
      return app.handle(request(method, path, body));
    };
    auto evaluate = [&] {
      const auto response = handle("POST", evaluatePath(variantId));
      CHECK(response.status == 200);
      return Json::parse(response.body);
    };
    CHECK(evaluate() == Json{{"kind", "disabled"}});
    CHECK(handle("PUT", POLICY_PATH, Json{{"enabled", true}, {"minPlaytests", 1}, {"minRatings", 1}}).status == 200);
    const auto oldBuild = seedPlayableBuild(deps, seeded, COMMIT_B);
    unwrap(evolution_streams::recordRevision(deps, {"KD", variantId, "Test the change", "", {}, {"evolution/rush/combo/main", COMMIT_A}}));
    const auto failed = handle("POST", "/api/hooks/build-events",
                               Json{{"projectCode", "KD"}, {"variantId", variantId}, {"commit", COMMIT_A}, {"dedupeKey", "failed-target"}, {"seq", 1}, {"state", "failed"}});
    CHECK(failed.status == 200);
    const Json firstHold = evaluate()["decision"];
    CHECK(firstHold["verdict"] == "held");
    CHECK(std::regex_search(firstHold["reason"].get<std::string>(), std::regex("failed")));

    const auto build = seedPlayableBuild(deps, seeded, COMMIT_A);
    auto recordTrial = [&](const std::string& id, const std::string& buildId, const std::string& commit, const Json& measurement) {
      Json body{{"id", id}, {"projectCode", "KD"}, {"variantId", variantId}, {"buildId", buildId}, {"commit", commit}, {"origin", "human"},
                {"summary", "Played"}, {"observedAt", "2026-11-21T05:34:03.000Z"}};
      return handle("POST", PLAYTEST_PATH, with(body, measurement));
    };
    auto rate = [&](const std::string& buildId) {
      return play_feedback::rateVariant(deps, {"KD", variantId, buildId, "tester", JsRecord<double>{{"fun", 4}, {"fit", 4}}});
    };
    CHECK(recordTrial("past", oldBuild.id, COMMIT_B, Json{{"outcome", "passed"}, {"criticalBug", false}}).status == 200);
    unwrap(rate(oldBuild.id));
    CHECK(recordTrial("legacy", build.id, COMMIT_A, Json::object()).status == 200);
    CHECK(recordTrial("incomplete", build.id, COMMIT_A, Json{{"outcome", "passed"}}).status == 400);
    const Json evidenceHold = evaluate()["decision"];
    CHECK(evidenceHold["verdict"] == "held");
    CHECK(evidenceHold["id"] != firstHold["id"]);
    CHECK(evaluate()["decision"]["id"] == evidenceHold["id"]);

    CHECK(recordTrial("current", build.id, COMMIT_A, Json{{"outcome", "passed"}, {"criticalBug", false}}).status == 200);
    const auto rating = unwrap(rate(build.id));
    auto a1 = std::async(std::launch::async, evaluate);
    auto a2 = std::async(std::launch::async, evaluate);
    const Json adopted = a1.get();
    const Json repeated = a2.get();
    CHECK(adopted["kind"] == "automatic");
    CHECK(adopted["decision"]["id"] == repeated["decision"]["id"]);
    CHECK(adopted["decision"]["verdict"] == "adopted");
    CHECK(adopted["decision"]["origin"] == "system");
    CHECK(adopted["decision"]["target"]["buildId"] == build.id);
    CHECK(adopted["decision"]["target"]["commit"] == COMMIT_A);
    CHECK(adopted["decision"]["integration"]["state"] == "awaiting");
    CHECK(adopted["decision"]["automation"]["playtestIds"] == Json{"current"});
    CHECK(adopted["decision"]["automation"]["ratingIds"] == Json::array({rating.id}));
    CHECK(std::regex_search(adopted["decision"]["reason"].get<std::string>(), std::regex("採用基準")));

    const auto manual = handle("POST", "/api/projects/KD/decisions",
                               Json{{"variantId", variantId}, {"verdict", "declined"}, {"reason", "Director override"}, {"decidedBy", "director"}});
    CHECK(manual.status == 201);
    CHECK(evaluate() == Json{{"kind", "manual"}, {"decision", Json::parse(manual.body)}});
    CHECK(deps.decisions->listByProject("KD").size() == 4);
    CHECK(unwrap(evolution_streams::loadProjectOverview(deps, "KD", variantId)).official.empty());
    cc_management_feed::deliverDueSignals(deps);
    std::vector<std::pair<std::string, std::string>> delivered;
    for (const auto& signal : gateways->calls.management) {
      if (signal.kind == cc_management_feed::SignalKind::Adoption) delivered.emplace_back(std::string(toString(signal.origin)), signal.projectCode);
    }
    CHECK(delivered == std::vector<std::pair<std::string, std::string>>{{"system", "KD"}, {"system", "KD"}, {"system", "KD"}, {"human", "KD"}});
  }

  TEST_CASE("repairs a missing adoption outbox entry on retry without recording a second decision") {
    auto [deps, gateways, db] = testDeps();
    const auto seeded = seedProject(deps);
    const Router app = createApp(deps);
    CHECK(app.handle(request("PUT", POLICY_PATH, Json{{"enabled", true}})).status == 200);
    auto brokenDeps = deps;
    brokenDeps.signals = std::make_shared<BrokenOutbox>(deps.signals);
    const Router brokenOutbox = createApp(brokenDeps);
    const auto evaluation = request("POST", evaluatePath(seeded.variant.id));
    CHECK_THROWS_WITH_AS(brokenOutbox.handle(evaluation), "outbox unavailable", std::runtime_error);
    const auto decisions = deps.decisions->listByProject("KD");
    REQUIRE(decisions.size() == 1);
    const auto saved = decisions[0];
    CHECK(deps.signals->listAll().empty());
    const auto retried = app.handle(evaluation);
    CHECK(retried.status == 200);
    CHECK(Json::parse(retried.body)["decision"]["id"] == saved.id);
    CHECK(deps.decisions->listByProject("KD").size() == 1);
    const auto entry = deps.signals->get("cf:adoption:" + saved.id);
    REQUIRE(entry);
    CHECK(entry->signal.origin == cc_management_feed::SignalOrigin::System);
  }
}
