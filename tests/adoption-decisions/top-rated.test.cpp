#include <doctest/doctest.h>

#include <algorithm>

#include "adoption-decisions/domain/top-rated.hpp"

using namespace conflux;
using namespace conflux::adoption_decisions;
using evolution_streams::Revision;
using evolution_streams::Tide;
using evolution_streams::TideStatus;
using evolution_streams::Variant;
using play_feedback::Rating;
using playable_results::Artifact;
using playable_results::Build;

namespace {

const std::string at = "2026-12-13T00:00:00.000Z";
const project_workspaces::RatingScale scale{1, 5, {{"fun", "面白さ"}}};

template <class T>
T unwrap(const Result<T>& r) {
  REQUIRE_MESSAGE(r.ok(), (r.ok() ? std::string() : r.error().code + ": " + r.error().message));
  return r.value();
}

std::vector<Tide> tides() {
  Tide open;
  open.id = "t-open";
  open.projectCode = "KD";
  open.slug = "rush";
  open.title = "速攻";
  open.concept_ = "c";
  open.status = TideStatus::Open;
  open.createdAt = at;
  Tide closed;
  closed.id = "t-closed";
  closed.projectCode = "KD";
  closed.slug = "slow";
  closed.title = "長期";
  closed.concept_ = "c";
  closed.createdAt = at;
  closed.status = TideStatus::Closed;
  closed.closure = evolution_streams::TideClosure{"r", evolution_streams::ProposalOrigin::Human, "d", at};
  return {open, closed};
}

Variant variant(const std::string& id, const std::string& tideId) {
  Variant v;
  v.id = id;
  v.projectCode = "KD";
  v.tideId = tideId;
  v.slug = id;
  v.title = "V " + id;
  v.concept_ = "c";
  v.createdAt = at;
  return v;
}

Revision revision(const std::string& variantId, const std::string& commit, const std::string& createdAt = at) {
  Revision r;
  r.id = "rev-" + variantId + "-" + commit;
  r.projectCode = "KD";
  r.tideId = "t";
  r.variantId = variantId;
  r.intent = "i";
  r.gitRef = evolution_streams::GitReference{"b", commit};
  r.createdAt = createdAt;
  return r;
}

Build build(const std::string& variantId, const std::string& commit) {
  Build b;
  b.id = "build-" + variantId + "-" + commit;
  b.projectCode = "KD";
  b.tideId = "t";
  b.variantId = variantId;
  b.commit = commit;
  b.origin = playable_results::BuildOrigin::HookReported;
  b.dedupeKey = b.id;
  b.state = playable_results::BuildState::Succeeded;
  b.eventSeq = 1;
  b.requestedAt = at;
  b.updatedAt = at;
  return b;
}

Artifact artifact(const Build& b) {
  Artifact a;
  a.id = "art-" + b.id;
  a.projectCode = "KD";
  a.buildId = b.id;
  a.tideId = "t";
  a.variantId = b.variantId;
  a.commit = b.commit;
  a.platform = "windows";
  a.delivery = playable_results::ArtifactDelivery::Download;
  a.uri = "https://x";
  a.createdAt = at;
  return a;
}

int ratingSeq = 0;
Rating rating(const Build& b, double fun) {
  Rating r;
  r.id = "r-" + std::to_string(++ratingSeq);
  r.projectCode = "KD";
  r.tideId = "t";
  r.variantId = b.variantId;
  r.playedBuild = play_feedback::PlayedBuildRef{b.id, b.commit};
  r.rater = "p";
  r.scores = JsRecord<double>{{"fun", fun}};
  r.scale = scale;
  r.source = play_feedback::CommentSource::CfUi;
  r.createdAt = at;
  return r;
}

TopRatedInput makeInput() {
  const Build oldA = build("a", "old");
  const Build curA = build("a", "new");
  const Build curB = build("b", "b1");
  const Build curC = build("c", "c1");
  TopRatedInput input;
  input.tides = tides();
  input.variants = {variant("a", "t-open"), variant("b", "t-closed"), variant("c", "t-open"), variant("d", "t-open")};
  input.revisions = {revision("a", "old", "2026-12-01T00:00:00.000Z"), revision("a", "new"), revision("b", "b1"), revision("c", "c1"),
                     revision("d", "d1")};
  input.builds = {oldA, curA, curB, curC};
  for (const auto& b : input.builds) input.artifacts.push_back(artifact(b));
  input.ratings = {
      rating(oldA, 5), rating(oldA, 5),  // past build: must not count for a
      rating(curA, 5), rating(curA, 4),  // (1 + 0.75) / 2 = 0.875
      rating(curB, 5),                   // 1.0, closed tide still listed
      rating(curC, 3),                   // 0.5 below default threshold
  };
  AdoptionDecision held;
  held.id = "dec-1";
  held.projectCode = "KD";
  held.tideId = "t-open";
  held.variantId = "a";
  held.verdict = Verdict::Held;
  held.reason = "wait";
  held.decidedBy = "auto";
  held.origin = DecisionOrigin::System;
  held.integration = IntegrationNotApplicable{};
  held.decidedAt = at;
  input.decisions = {held};
  return input;
}

std::vector<std::string> ids(const std::vector<TopRatedVariant>& ranked) {
  std::vector<std::string> out;
  for (const auto& e : ranked) out.push_back(e.variantId);
  return out;
}

}  // namespace

TEST_SUITE("top-rated variants (C-27)") {
  TEST_CASE("ranks by the normalised mean of the target build ratings and keeps tide status and decision") {
    auto input = makeInput();
    input.query = {20, 0.75};
    const auto ranked = rankTopRatedVariants(input);
    REQUIRE(ranked.size() == 2);
    CHECK(ranked[0].variantId == "b");
    CHECK(ranked[0].averageScore == 1);
    CHECK(ranked[0].ratingCount == 1);
    CHECK(ranked[1].variantId == "a");
    CHECK(ranked[1].averageScore == 0.875);
    CHECK(ranked[1].ratingCount == 2);
    CHECK(ranked[0].tideStatus == TideStatus::Closed);
    CHECK(ranked[1].tideSlug == "rush");
    CHECK(ranked[1].buildId == build("a", "new").id);
    REQUIRE(ranked[1].latestDecision.has_value());
    CHECK(ranked[1].latestDecision->verdict == Verdict::Held);
    CHECK_FALSE(ranked[0].latestDecision.has_value());
  }

  TEST_CASE("applies the threshold and limit and never lists variants without ratings") {
    auto input = makeInput();
    input.query = {20, 0};
    CHECK(ids(rankTopRatedVariants(input)) == std::vector<std::string>{"b", "a", "c"});
    input.query = {1, 0};
    CHECK(ids(rankTopRatedVariants(input)) == std::vector<std::string>{"b"});
  }

  TEST_CASE("parses the query with defaults and rejects out-of-range values") {
    CHECK(unwrap(parseTopRatedQuery(std::nullopt, std::nullopt)) == TopRatedQuery{20, 0.75});
    CHECK(unwrap(parseTopRatedQuery("5", "0.5")) == TopRatedQuery{5, 0.5});
    using Opt = std::optional<std::string>;
    const std::vector<std::pair<Opt, Opt>> bad{{"0", std::nullopt},  {"101", std::nullopt}, {"1.5", std::nullopt}, {"x", std::nullopt},
                                               {std::nullopt, "1.1"}, {std::nullopt, "-0.1"}, {std::nullopt, "abc"}};
    for (const auto& [limit, min] : bad) {
      const auto result = parseTopRatedQuery(limit, min);
      REQUIRE_FALSE(result.ok());
      CHECK(result.error().code == "invalid_query");
    }
  }
}
