#include <doctest/doctest.h>

#include <algorithm>

#include "play-feedback/domain/comment-rules.hpp"
#include "play-feedback/domain/debug-intake.hpp"
#include "play-feedback/domain/rating-rules.hpp"
#include "play-feedback/domain/trace.hpp"

using namespace conflux;
using namespace conflux::play_feedback;

namespace {

const std::string at = "2026-09-18T00:00:00.000Z";
const VariantFacts variant{"v1", "KD", "t1"};
const BuildFacts build{"b1", "KD", "v1", "aaa1111"};

Comment human(const std::string& id, const std::string& body = "x", std::optional<std::string> parentId = std::nullopt) {
  Comment c;
  c.id = id;
  c.projectCode = "KD";
  c.tideId = "t1";
  c.variantId = "v1";
  c.author = HumanAuthor{"p"};
  c.body = body;
  c.source = CommentSource::CfUi;
  c.parentId = std::move(parentId);
  c.createdAt = at;
  return c;
}

CommentDraft draft(CommentAuthor author, std::string body, CommentSource source) {
  CommentDraft d;
  d.projectCode = "KD";
  d.variantId = "v1";
  d.author = std::move(author);
  d.body = std::move(body);
  d.source = source;
  return d;
}

}  // namespace

TEST_SUITE("comments") {
  TEST_CASE("accepts a one-word impression") {
    const auto r = planComment({variant, std::nullopt, std::nullopt, {}}, draft(HumanAuthor{"p"}, "楽しい", CommentSource::CfUi), {"c", at});
    CHECK(r.ok());
  }

  TEST_CASE("keeps AI summaries distinct and requires human sources") {
    const auto summary = draft(AiSummaryAuthor{"claude", {"c1"}}, "s", CommentSource::Ai);
    const auto noSources = planComment({variant, std::nullopt, std::nullopt, {}}, summary, {"c", at});
    CHECK_FALSE(noSources.ok());
    const auto ok = planComment({variant, std::nullopt, std::nullopt, {human("c1")}}, summary, {"c", at});
    REQUIRE(ok.ok());
    CHECK(std::holds_alternative<AiSummaryAuthor>(ok.value().author));
  }

  TEST_CASE("refuses a played build of another variant") {
    BuildFacts other = build;
    other.variantId = "v2";
    auto d = draft(HumanAuthor{"p"}, "x", CommentSource::CfUi);
    d.playedBuildId = "b1";
    const auto r = planComment({variant, std::nullopt, other, {}}, d, {"c", at});
    REQUIRE_FALSE(r.ok());
    CHECK(r.error().code == "build_mismatch");
  }

  TEST_CASE("threads replies under their parent") {
    const auto threads = buildThreads({human("a"), human("b", "y", "a")});
    REQUIRE(threads.size() == 1);
    REQUIRE(threads[0].replies.size() == 1);
    CHECK(threads[0].replies[0].comment.id == "b");
  }
}

TEST_SUITE("debug intake") {
  const DebugBuildClaim claim{"KD", "v1", "b1", "aaa1111"};

  TEST_CASE("is closed for projects outside Cf Flow") {
    const auto r = admitDebugPost({false, variant, build, claim});
    REQUIRE_FALSE(r.ok());
    CHECK(r.error().code == "conflux_flow_not_enabled");
  }

  TEST_CASE("binds to the reported build and rejects a commit mismatch") {
    CHECK(admitDebugPost({true, variant, build, claim}).ok());
    DebugBuildClaim other = claim;
    other.commit = "bbb2222";
    CHECK_FALSE(admitDebugPost({true, variant, build, other}).ok());
  }
}

TEST_SUITE("ratings") {
  const project_workspaces::RatingScale scale{1, 5, {{"fun", "f"}}};

  RatingDraft ratingDraft() {
    return RatingDraft{"KD", "t1", "v1", PlayedBuildRef{"b1", "aaa1111"}, "p", JsRecord<double>{{"fun", 4}}, CommentSource::CfUi};
  }

  TEST_CASE("needs a declared scale") {
    CHECK_FALSE(planRating(std::nullopt, ratingDraft(), {"r", at}).ok());
    CHECK(planRating(scale, ratingDraft(), {"r", at}).ok());
    auto tooHigh = ratingDraft();
    tooHigh.scores = JsRecord<double>{{"fun", 9}};
    CHECK_FALSE(planRating(scale, tooHigh, {"r", at}).ok());
  }

  TEST_CASE("never presents an older build rating as the current build") {
    auto r = [&](const std::string& id, const std::string& buildId, double fun) {
      const auto d = ratingDraft();
      Rating rating;
      rating.id = id;
      rating.projectCode = d.projectCode;
      rating.tideId = d.tideId;
      rating.variantId = d.variantId;
      rating.playedBuild = PlayedBuildRef{buildId, buildId};
      rating.rater = d.rater;
      rating.scores = JsRecord<double>{{"fun", fun}};
      rating.scale = scale;
      rating.source = d.source;
      rating.createdAt = at;
      return rating;
    };
    const auto summary = summarizeRatings({r("1", "old", 5), r("2", "new", 2)}, std::string("new"));
    REQUIRE_FALSE(summary.empty());
    CHECK(summary[0].buildId == "new");
    CHECK(summary[0].isCurrent);
    const auto old = std::find_if(summary.begin(), summary.end(), [](const BuildRatingSummary& s) { return s.buildId == "old"; });
    REQUIRE(old != summary.end());
    CHECK_FALSE(old->isCurrent);
    CHECK_FALSE(summarizeRatings({r("1", "old", 5)}, std::string("new"))[0].isCurrent);
  }
}

TEST_SUITE("trace") {
  TEST_CASE("follows an opinion through its AI summary to requests and decisions") {
    const auto t = traceComment("c1", FollowUpFacts{{{"q1", "T", "spawned", {"s1"}}}, {{"d1", "declined", "R", {"c1"}}}, {{"s1", {"c1"}}}});
    CHECK(t.summarizedBy == std::vector<std::string>{"s1"});
    REQUIRE(t.requests.size() == 1);
    CHECK(t.requests[0].id == "q1");
    REQUIRE(t.decisions.size() == 1);
    CHECK(t.decisions[0].reason == "R");
  }
}
