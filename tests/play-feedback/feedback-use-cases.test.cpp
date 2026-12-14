#include <doctest/doctest.h>

#include "evolution-streams/application/flow-use-cases.hpp"
#include "evolution-streams/application/project-overview.hpp"
#include "play-feedback/application/feedback-use-cases.hpp"
#include "support/fixtures.hpp"
#include "support/seed.hpp"

using namespace conflux;
using namespace conflux::testing;
using namespace conflux::play_feedback;

namespace {

CommentDraft humanComment(const std::string& variantId, const std::string& name, const std::string& body) {
  CommentDraft d;
  d.projectCode = "KD";
  d.variantId = variantId;
  d.author = HumanAuthor{name};
  d.body = body;
  d.source = CommentSource::CfUi;
  return d;
}

}  // namespace

TEST_SUITE("feedback use cases") {
  TEST_CASE("debug-screen posts land in the same flow as Cf UI comments") {
    auto [deps, gateways, db] = testDeps();
    const auto s = seedProject(deps, {true, std::nullopt});
    const auto build = seedPlayableBuild(deps, s, COMMIT_A);
    unwrap(postComment(deps, humanComment(s.variant.id, "dir", "UI から")));
    const auto posted = unwrap(ingestDebugFeedback(
        deps, DebugFeedbackInput{{"KD", s.variant.id, build.id, COMMIT_A}, "tester", "速すぎる", JsRecord<double>{{"fun", 4}, {"fit", 3}}}));
    REQUIRE(posted.comment.has_value());
    CHECK(posted.comment->source == CommentSource::DebugScreen);
    REQUIRE(posted.rating.has_value());
    CHECK(posted.rating->playedBuild.buildId == build.id);
    const auto o = unwrap(evolution_streams::loadProjectOverview(deps, "KD", s.variant.id));
    REQUIRE(o.selected.has_value());
    CHECK(o.selected->threads.size() == 2);
  }

  TEST_CASE("refuses debug posts while Cc has not enabled Cf Flow") {
    auto [deps, gateways, db] = testDeps();
    const auto s = seedProject(deps);
    const auto build = seedPlayableBuild(deps, s, COMMIT_A);
    const auto r = ingestDebugFeedback(deps, DebugFeedbackInput{{"KD", s.variant.id, build.id, COMMIT_A}, "p", "x", std::nullopt});
    CHECK(errorCode(r) == "conflux_flow_not_enabled");
    CHECK(deps.comments->listByProject("KD").empty());
  }

  TEST_CASE("stores nothing when half of a debug post is invalid") {
    auto [deps, gateways, db] = testDeps();
    const auto s = seedProject(deps, {true, std::nullopt});
    const auto build = seedPlayableBuild(deps, s, COMMIT_A);
    const auto r = ingestDebugFeedback(
        deps, DebugFeedbackInput{{"KD", s.variant.id, build.id, COMMIT_A}, "p", "ok", JsRecord<double>{{"fun", 99}, {"fit", 1}}});
    CHECK_FALSE(r.ok());
    CHECK(deps.comments->listByProject("KD").empty());
  }

  TEST_CASE("ratings of the older build stay marked as past after a newer target build") {
    auto [deps, gateways, db] = testDeps();
    const auto s = seedProject(deps);
    const auto old = seedPlayableBuild(deps, s, COMMIT_A);
    unwrap(rateVariant(deps, RateInput{"KD", s.variant.id, old.id, "p", JsRecord<double>{{"fun", 5}, {"fit", 5}}}));
    unwrap(evolution_streams::recordRevision(
        deps, evolution_streams::RevisionDraft{"KD", s.variant.id, "next", "", {}, {"evolution/rush/combo/main", COMMIT_B}}));
    seedPlayableBuild(deps, s, COMMIT_B);
    const auto o = unwrap(evolution_streams::loadProjectOverview(deps, "KD", s.variant.id));
    REQUIRE(o.selected.has_value());
    REQUIRE_FALSE(o.selected->ratings.empty());
    CHECK(o.selected->ratings[0].buildId == old.id);
    CHECK(o.selected->ratings[0].isCurrent == false);
  }
}
