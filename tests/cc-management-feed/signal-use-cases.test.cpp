#include <doctest/doctest.h>

#include "cc-management-feed/application/signal-use-cases.hpp"
#include "play-feedback/application/feedback-use-cases.hpp"
#include "support/fixtures.hpp"
#include "support/seed.hpp"

using namespace conflux;
using namespace conflux::testing;
using namespace conflux::cc_management_feed;

namespace {

play_feedback::CommentDraft comment(const std::string& variantId, const std::string& body) {
  play_feedback::CommentDraft d;
  d.projectCode = "KD";
  d.variantId = variantId;
  d.author = play_feedback::HumanAuthor{"p"};
  d.body = body;
  d.source = play_feedback::CommentSource::CfUi;
  return d;
}

}  // namespace

TEST_SUITE("management signal use cases") {
  TEST_CASE("queues a stored comment once and delivers it to Cc") {
    auto [deps, gateways, db] = testDeps();
    const auto s = seedProject(deps);
    const auto stored = unwrap(play_feedback::postComment(deps, comment(s.variant.id, "重い")));
    queueFeedbackSignals(deps, {stored, std::nullopt});
    queueFeedbackSignals(deps, {stored, std::nullopt});
    CHECK(deps.signals->listAll().size() == 1);
    CHECK(deliverDueSignals(deps) == 1);
    CHECK(gateways->calls.management.size() == 1);
    REQUIRE_FALSE(gateways->calls.management.empty());
    CHECK(gateways->calls.management[0].origin == SignalOrigin::Human);
    REQUIRE_FALSE(deps.signals->listAll().empty());
    CHECK(deps.signals->listAll()[0].status == OutboxStatus::Delivered);
    CHECK(deliverDueSignals(deps) == 0);
  }

  TEST_CASE("keeps entries pending while Cc is unreachable") {
    auto [deps, gateways, db] = testDeps();
    gateways->managementOutcome = NotConnected{"down"};
    const auto s = seedProject(deps);
    const auto stored = unwrap(play_feedback::postComment(deps, comment(s.variant.id, "x")));
    queueFeedbackSignals(deps, {stored, std::nullopt});
    deliverDueSignals(deps);
    const auto all = deps.signals->listAll();
    REQUIRE(all.size() >= 1);
    const auto& entry = all[0];
    CHECK(entry.status == OutboxStatus::Pending);
    CHECK(entry.attempts == 1);
    CHECK(entry.lastResult.value_or("").find("未接続") != std::string::npos);
  }
}
