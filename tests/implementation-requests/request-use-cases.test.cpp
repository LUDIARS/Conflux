#include <doctest/doctest.h>

#include "implementation-requests/application/request-use-cases.hpp"
#include "implementation-requests/domain/request-rules.hpp"
#include "play-feedback/application/feedback-use-cases.hpp"
#include "support/fixtures.hpp"
#include "support/seed.hpp"

using namespace conflux;
using namespace conflux::testing;
using namespace conflux::implementation_requests;

namespace {

struct Setup {
  AppDeps deps;
  std::shared_ptr<FakeGateways> gateways;
  std::shared_ptr<adapters::MemoryDatabase> db;
  Seeded s;
  play_feedback::Comment comment;
  RequestDraft draft;
};

Setup setup() {
  auto t = testDeps();
  auto s = seedProject(t.deps);
  play_feedback::CommentDraft c;
  c.projectCode = "KD";
  c.variantId = s.variant.id;
  c.author = play_feedback::HumanAuthor{"p"};
  c.body = "ターンが長い";
  c.source = play_feedback::CommentSource::CfUi;
  auto comment = unwrap(play_feedback::postComment(t.deps, c));
  RequestDraft draft{"KD", s.variant.id, "discord-kd", "ターン短縮", "10→8", "shorter-turns", {comment.id}, "dir"};
  return Setup{std::move(t.deps), std::move(t.gateways), std::move(t.db), std::move(s), std::move(comment), std::move(draft)};
}

}  // namespace

TEST_SUITE("implementation requests") {
  TEST_CASE("spawns at the preconfigured destination with the flow and source comments, then selects the flow") {
    auto t = setup();
    t.gateways->spawnOutcome = Accepted<SpawnAccepted>{{"sess-9", "run-1"}};
    const auto r = unwrap(requestImplementation(t.deps, t.draft));
    CHECK(r.state == RequestState::Spawned);
    CHECK(r.ccSessionId == "sess-9");
    REQUIRE(t.gateways->calls.spawn.size() >= 1);
    CHECK(Json(t.gateways->calls.spawn[0].destination) == Json::parse(R"({"kind":"discord","address":{"guildId":"g1","channelId":"c1"}})"));
    REQUIRE(t.gateways->calls.spawn[0].sourceComments.size() >= 1);
    CHECK(t.gateways->calls.spawn[0].sourceComments[0].id == t.comment.id);
    REQUIRE(t.gateways->calls.select.size() >= 1);
    CHECK(t.gateways->calls.select[0].sessionId == "sess-9");
    CHECK(r.harnessSelection == flow_isolation::SelectionState::NotConnected);
  }

  TEST_CASE("refuses destinations that were not preconfigured") {
    auto t = setup();
    auto draft = t.draft;
    draft.destinationId = "slack-x";
    const auto r = requestImplementation(t.deps, draft);
    CHECK(errorCode(r) == "destination_not_configured");
  }

  TEST_CASE("an unknown spawn result is reconciled, not resent") {
    auto t = setup();
    t.gateways->spawnOutcome = UnknownOutcome{"timeout"};
    const auto first = unwrap(requestImplementation(t.deps, t.draft));
    CHECK(first.state == RequestState::Unknown);
    const auto again = unwrap(requestImplementation(t.deps, t.draft));
    CHECK(again.id == first.id);
    CHECK(t.gateways->calls.spawn.size() == 1);

    t.gateways->spawnLookup = SpawnFound{"sess-late", std::nullopt};
    const auto reconciled = unwrap(reconcileRequest(t.deps, {"KD", first.id, true}));
    CHECK(reconciled.state == RequestState::Spawned);
    CHECK(t.gateways->calls.spawn.size() == 1);
  }

  TEST_CASE("resends only after Cc confirms absence") {
    auto t = setup();
    t.gateways->spawnOutcome = UnknownOutcome{"timeout"};
    const auto first = unwrap(requestImplementation(t.deps, t.draft));
    t.gateways->spawnLookup = SpawnUnavailable{"no route"};
    CHECK(unwrap(reconcileRequest(t.deps, {"KD", first.id, true})).state == RequestState::Unknown);
    t.gateways->spawnLookup = SpawnAbsent{};
    t.gateways->spawnOutcome = Accepted<SpawnAccepted>{{"s2", std::nullopt}};
    CHECK(unwrap(reconcileRequest(t.deps, {"KD", first.id, true})).state == RequestState::Spawned);
    CHECK(t.gateways->calls.spawn.size() == 2);
  }

  TEST_CASE("an undeployed spawn route leaves the request not_sent") {
    auto t = setup();
    const auto r = unwrap(requestImplementation(t.deps, t.draft));
    CHECK(r.state == RequestState::NotSent);
    CHECK(nextSpawnAction(r) == SpawnAction::Send);
  }

  TEST_CASE("state machine: rejected needs a new request") {
    ImplementationRequest base;
    base.state = RequestState::Requested;
    base.attempts = {};
    const auto rejected = applySpawnOutcome(base, Rejected{400, "bad"}, "now");
    CHECK(nextSpawnAction(rejected) == SpawnAction::None);
  }
}
