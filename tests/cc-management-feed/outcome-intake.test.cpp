// Port of the TS outcome-intake test. The TS test drives the HTTP app (createApp) and the real Cc
// management-events gateway over a stubbed fetch. The Web UI is not ported and the JSON API / Cc
// gateway are other adapters, so this port drives the same use cases the routes call
// (ingestBuildEvent, decideAdoption, recordPlaytestResult, deliverDueSignals) with the same data:
//   - HTTP 200/201/303 -> the use case returns ok; 422 -> its refusal code; 409 -> playtest_result_conflict.
//   - The declined decision posted through the (dropped) HTML form goes to the same decideAdoption.
//   - Concurrent requests (`Promise.all`) run on two threads.
//   - The Cc wire mapping (`source: 'cf'`, snake_case keys, `observed_at` as epoch ms) belongs to the
//     Cc gateway adapter; here the delivered ManagementSignal fields are asserted instead.
//   - The hook-token refusal (401 without a token) is an HTTP concern covered by the hook-auth tests.
#include <doctest/doctest.h>

#include <functional>
#include <stdexcept>
#include <thread>

#include "adoption-decisions/application/decision-use-cases.hpp"
#include "cc-management-feed/application/signal-use-cases.hpp"
#include "playable-results/application/build-use-cases.hpp"
#include "playable-results/application/playtest-use-case.hpp"
#include "shared/text.hpp"
#include "support/fixtures.hpp"
#include "support/seed.hpp"

using namespace conflux;
using namespace conflux::testing;
using namespace conflux::playable_results;
using cc_management_feed::ManagementSignal;
using cc_management_feed::SignalKind;
using cc_management_feed::SignalOrigin;

namespace {

const std::string observedAt = "2026-11-21T05:34:03.000Z";

/** `Object.assign(Object.create(store), { put: failPut })`: reads go to the store, writes throw. */
template <class T>
class FailingPutStore final : public RecordStore<T> {
 public:
  explicit FailingPutStore(std::shared_ptr<RecordStore<T>> inner) : inner_(std::move(inner)) {}
  std::vector<T> listAll() const override { return inner_->listAll(); }
  std::vector<T> listByProject(const std::string& projectCode) const override { return inner_->listByProject(projectCode); }
  std::optional<T> get(const std::string& id) const override { return inner_->get(id); }
  void put(const T&) override { throw std::runtime_error("write failed"); }

 private:
  std::shared_ptr<RecordStore<T>> inner_;
};

template <class T>
std::shared_ptr<RecordStore<T>> failPut(std::shared_ptr<RecordStore<T>> store) {
  return std::make_shared<FailingPutStore<T>>(std::move(store));
}

/** Stands in for the HTTP gateway: records what would be sent and answers `{ created: true }`. */
class CapturingGateway final : public cc_management_feed::CcManagementEventsGateway {
 public:
  std::vector<ManagementSignal> sent;
  ExternalOutcome<cc_management_feed::EventCreated> send(const ManagementSignal& signal) override {
    sent.push_back(signal);
    return Accepted<cc_management_feed::EventCreated>{{true}};
  }
};

/** Runs two calls concurrently, like `Promise.all([a(), b()])`. */
template <class R>
std::pair<R, R> both(const std::function<R()>& call) {
  std::optional<R> first;
  std::optional<R> second;
  std::thread t1([&] { first.emplace(call()); });
  std::thread t2([&] { second.emplace(call()); });
  t1.join();
  t2.join();
  return {std::move(*first), std::move(*second)};
}

BuildEvent hookEvent(const std::string& variantId, const std::string& dedupeKey, double seq, BuildState state) {
  BuildEvent e;
  e.projectCode = "KD";
  e.variantId = variantId;
  e.commit = COMMIT_A;
  e.dedupeKey = dedupeKey;
  e.seq = seq;
  e.state = state;
  return e;
}

adoption_decisions::DecisionDraft decision(const std::string& variantId, adoption_decisions::Verdict verdict, const std::string& reason,
                                           std::optional<std::string> commit) {
  adoption_decisions::DecisionDraft d;
  d.projectCode = "KD";
  d.variantId = variantId;
  d.verdict = verdict;
  d.reason = reason;
  d.decidedBy = "director";
  d.commit = std::move(commit);
  return d;
}

PlaytestResult playtestReport(const std::string& variantId, const std::string& id, const std::string& buildId, SignalOrigin origin,
                              const std::string& summary) {
  PlaytestResult r;
  r.projectCode = "KD";
  r.variantId = variantId;
  r.commit = COMMIT_A;
  r.id = id;
  r.buildId = buildId;
  r.origin = origin;
  r.summary = summary;
  r.observedAt = observedAt;
  return r;
}

const Build& buildOfEffect(const BuildEventEffect& effect) {
  return std::visit([](const auto& e) -> const Build& { return e.build; }, effect);
}

}  // namespace

TEST_SUITE("management feed outcome intake") {
  TEST_CASE("delivers saved decisions, terminal builds and playtest outcomes through the Cc event contract") {
    auto t = testDeps();
    auto& deps = t.deps;
    auto settings = workspaceInput();
    settings.ccProjectCode = "ENGINE";
    const auto variant = seedProject(deps, {false, settings}).variant;
    const auto publishBuild = [&](double seq, BuildState state, bool withArtifacts) {
      auto event = hookEvent(variant.id, "game-build", seq, state);
      if (withArtifacts) event.artifacts = std::vector<ReportedArtifact>{{"web", ArtifactDelivery::Download, "https://example.test/game", std::nullopt, std::nullopt}};
      return ingestBuildEvent(deps, event);
    };

    CHECK(publishBuild(1, BuildState::Running, false).ok());
    CHECK(deps.signals->listAll().empty());
    const auto [built, replay] = both<Result<BuildEventEffect>>([&] { return publishBuild(2, BuildState::Succeeded, true); });
    REQUIRE(built.ok());
    CHECK(replay.ok());
    CHECK(deps.artifacts->listAll().size() == 1);
    const auto buildId = buildOfEffect(built.value()).id;

    std::string longReason = "改善\n";
    for (int i = 0; i < 2100; ++i) longReason += "あ";
    CHECK(adoption_decisions::decideAdoption(deps, decision(variant.id, adoption_decisions::Verdict::Adopted, longReason, COMMIT_A)).ok());
    // Posted through the HTML form in TS (303); the form route calls the same use case.
    CHECK(adoption_decisions::decideAdoption(deps, decision(variant.id, adoption_decisions::Verdict::Declined, "見送り", std::nullopt)).ok());

    const auto report = playtestReport(variant.id, "session-41", buildId, SignalOrigin::Ai, "後半で難度が上がった");
    auto otherCommit = report;
    otherCommit.commit = COMMIT_B;
    CHECK(errorCode(recordPlaytestResult(deps, otherCommit)) == "playtest_build_mismatch");
    auto badTime = report;
    badTime.observedAt = "tomorrow";
    CHECK(errorCode(recordPlaytestResult(deps, badTime)) == "invalid_playtest_result");
    const auto [dup1, dup2] = both<Result<PlaytestResult>>([&] { return recordPlaytestResult(deps, report); });
    CHECK(dup1.ok());
    CHECK(dup2.ok());
    auto changed = report;
    changed.summary = "changed";
    CHECK(errorCode(recordPlaytestResult(deps, changed)) == "playtest_result_conflict");
    CHECK(deps.playtestResults->listAll().size() == 1);

    auto gateway = std::make_shared<CapturingGateway>();
    auto withGateway = deps;
    withGateway.managementEvents = gateway;
    CHECK(cc_management_feed::deliverDueSignals(withGateway) == 4);
    REQUIRE(gateway->sent.size() == 4);
    const std::vector<std::pair<SignalKind, SignalOrigin>> expected{
        {SignalKind::Build, SignalOrigin::System},
        {SignalKind::Adoption, SignalOrigin::Human},
        {SignalKind::Adoption, SignalOrigin::Human},
        {SignalKind::Playtest, SignalOrigin::Ai},
    };
    for (std::size_t i = 0; i < expected.size(); ++i) {
      CHECK(gateway->sent[i].kind == expected[i].first);
      CHECK(gateway->sent[i].origin == expected[i].second);
    }
    for (const auto& event : gateway->sent) {
      CHECK(event.projectCode == "KD");
      CHECK(event.targetKey == "variant/" + variant.id);
    }
    CHECK(gateway->sent[0].eventKey == "cf:build:" + buildId);
    CHECK(gateway->sent[0].summary.rfind("succeeded ", 0) == 0);
    CHECK(utf16Length(gateway->sent[1].summary) == 2000);
    CHECK(gateway->sent[1].summary.rfind("adopted 改善 あ", 0) == 0);
    CHECK(gateway->sent[3].eventKey == "cf:playtest:" + report.id);
    CHECK(gateway->sent[3].observedAt == observedAt);
    const std::string tail = "後半で難度が上がった";
    const auto& summary3 = gateway->sent[3].summary;
    CHECK((summary3.size() >= tail.size() && summary3.compare(summary3.size() - tail.size(), tail.size(), tail) == 0));
    CHECK(cc_management_feed::deliverDueSignals(withGateway) == 0);
    CHECK(publishBuild(2, BuildState::Succeeded, true).ok());
    CHECK(recordPlaytestResult(deps, report).ok());
    CHECK(cc_management_feed::deliverDueSignals(withGateway) == 0);
  }

  TEST_CASE("preserves successful saves when enqueue fails and queues nothing when the source save fails") {
    auto t = testDeps();
    auto& deps = t.deps;
    const auto variant = seedProject(deps).variant;
    auto event = hookEvent(variant.id, "failed-build", 1, BuildState::Failed);
    event.failureSummary = "コンパイル失敗";
    const auto declined = decision(variant.id, adoption_decisions::Verdict::Declined, "冗長", std::nullopt);

    auto brokenSave = deps;
    brokenSave.builds = failPut(deps.builds);
    CHECK_THROWS_WITH(ingestBuildEvent(brokenSave, event), doctest::Contains("write failed"));
    CHECK(deps.signals->listAll().empty());

    auto brokenOutbox = deps;
    brokenOutbox.signals = failPut(deps.signals);
    CHECK(adoption_decisions::decideAdoption(brokenOutbox, declined).ok());
    CHECK(ingestBuildEvent(brokenOutbox, event).ok());
    CHECK(deps.decisions->listAll().size() == 1);
    REQUIRE_FALSE(deps.builds->listAll().empty());
    CHECK(deps.builds->listAll()[0].state == BuildState::Failed);

    auto playableEvent = event;
    playableEvent.dedupeKey = "playable";
    playableEvent.state = BuildState::Succeeded;
    const auto playable = ingestBuildEvent(deps, playableEvent);
    REQUIRE(playable.ok());
    const auto report = playtestReport(variant.id, "human-17", buildOfEffect(playable.value()).id, SignalOrigin::Human, "試遊完了");
    auto brokenResultSave = deps;
    brokenResultSave.playtestResults = failPut(deps.playtestResults);
    CHECK_THROWS_WITH(recordPlaytestResult(brokenResultSave, report), doctest::Contains("write failed"));
    CHECK_FALSE(deps.signals->get("cf:playtest:" + report.id).has_value());
    CHECK(recordPlaytestResult(brokenOutbox, report).ok());
    CHECK(deps.playtestResults->listAll().size() == 1);
    CHECK_FALSE(deps.signals->get("cf:playtest:" + report.id).has_value());
    CHECK(recordPlaytestResult(deps, report).ok());
    const auto queued = deps.signals->get("cf:playtest:" + report.id);
    REQUIRE(queued.has_value());
    CHECK(queued->signal.origin == SignalOrigin::Human);
  }
}
