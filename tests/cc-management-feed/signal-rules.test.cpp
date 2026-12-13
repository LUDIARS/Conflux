#include <doctest/doctest.h>

#include "cc-management-feed/domain/signal-rules.hpp"
#include "shared/text.hpp"

using namespace conflux;
using namespace conflux::cc_management_feed;
using play_feedback::Comment;
using play_feedback::Rating;

namespace {

Comment baseComment() {
  Comment c;
  c.id = "comment_1";
  c.projectCode = "KD";
  c.tideId = "t1";
  c.variantId = "v1";
  c.author = play_feedback::HumanAuthor{"tester"};
  c.body = "操作が重い";
  c.source = play_feedback::CommentSource::CfUi;
  c.createdAt = "2026-10-01T00:00:00.000Z";
  return c;
}

}  // namespace

TEST_SUITE("management signal rules") {
  TEST_CASE("reports a human comment as origin=human on its variant") {
    const auto s = commentSignal(baseComment());
    CHECK(s.eventKey == "cf:comment:comment_1");
    CHECK(s.kind == SignalKind::Comment);
    CHECK(s.origin == SignalOrigin::Human);
    CHECK(s.targetKey == "variant/v1");
    CHECK(s.summary == "tester: 操作が重い");
  }

  TEST_CASE("reports AI summaries as origin=ai so Cc never takes them as human requests") {
    Comment c = baseComment();
    c.author = play_feedback::AiSummaryAuthor{"dots", {"comment_0"}};
    c.source = play_feedback::CommentSource::Ai;
    const auto s = commentSignal(c);
    CHECK(s.origin == SignalOrigin::Ai);
    CHECK(s.kind == SignalKind::AiSummary);
  }

  TEST_CASE("marks replies and clips long bodies to the Cc summary limit") {
    Comment c = baseComment();
    c.parentId = "comment_0";
    c.body = repeatString("あ", 5000);
    const auto s = commentSignal(c);
    CHECK(s.kind == SignalKind::Reply);
    CHECK(utf16Length(s.summary) == SUMMARY_LIMIT);
  }

  TEST_CASE("summarises a rating with its played build") {
    Rating rating;
    rating.id = "rating_1";
    rating.projectCode = "KD";
    rating.tideId = "t1";
    rating.variantId = "v1";
    rating.playedBuild = play_feedback::PlayedBuildRef{"b1", "abcdef0123456789"};
    rating.rater = "tester";
    rating.scores = JsRecord<double>{{"fun", 4}};
    rating.source = play_feedback::CommentSource::DebugScreen;
    rating.createdAt = "2026-10-01T00:00:00.000Z";
    const auto s = ratingSignal(rating);
    CHECK(s.eventKey == "cf:rating:rating_1");
    CHECK(s.origin == SignalOrigin::Human);
    // /abcdef012345.*fun=4/
    const auto commitAt = s.summary.find("abcdef012345");
    REQUIRE(commitAt != std::string::npos);
    CHECK(s.summary.find("fun=4", commitAt) != std::string::npos);
    CHECK(s.summary == "tester の評価 (abcdef012345): fun=4");
  }

  TEST_CASE("retries not_connected and unknown with backoff, stops on delivery or refusal") {
    const std::string now = "2026-10-01T00:00:00.000Z";
    const auto entry = newEntry(commentSignal(baseComment()), now);
    CHECK(isDue(entry, now));
    const auto retry = afterAttempt(entry, ExternalOutcome<AcceptedTrue>{UnknownOutcome{"timeout"}}, now);
    CHECK(retry.status == OutboxStatus::Pending);
    CHECK(retry.attempts == 1);
    CHECK_FALSE(isDue(retry, now));
    CHECK(retry.nextAttemptAt > now);
    CHECK(retry.nextAttemptAt == "2026-10-01T00:00:15.000Z");
    struct Created {
      bool created;
    };
    CHECK(afterAttempt(retry, ExternalOutcome<Created>{Accepted<Created>{{false}}}, now).status == OutboxStatus::Delivered);
    CHECK(afterAttempt(retry, ExternalOutcome<Created>{Rejected{409, "conflict"}}, now).status == OutboxStatus::Refused);
  }
}
