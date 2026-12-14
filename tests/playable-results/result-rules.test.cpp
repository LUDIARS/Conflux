#include <doctest/doctest.h>

#include "playable-results/domain/build-events.hpp"
#include "playable-results/domain/build-requests.hpp"
#include "playable-results/domain/result-status.hpp"

using namespace conflux;
using namespace conflux::playable_results;

namespace {

const std::string at = "2026-09-18T00:00:00.000Z";
const project_workspaces::BuildSettings settings{{project_workspaces::BuildTrigger::VariantMainlineUpdated}, {"windows"}};
const BuildTarget target{"KD", "t1", "v1", "aaa1111"};

Build build() {
  Build b;
  b.id = "b1";
  b.projectCode = target.projectCode;
  b.tideId = target.tideId;
  b.variantId = target.variantId;
  b.commit = target.commit;
  b.origin = BuildOrigin::VariantMainlineUpdated;
  b.dedupeKey = "k";
  b.state = BuildState::Requested;
  b.eventSeq = 0;
  b.requestedAt = at;
  b.updatedAt = at;
  return b;
}

Build build(BuildState state) {
  Build b = build();
  b.state = state;
  return b;
}

}  // namespace

TEST_SUITE("build requests") {
  TEST_CASE("a repeated flow hook returns the same build instead of restarting") {
    const auto first = planFlowBuild({}, settings, target, BuildOrigin::VariantMainlineUpdated, {"b1", at});
    REQUIRE(first.ok());
    REQUIRE(std::holds_alternative<BuildRequestSend>(first.value()));
    const auto again = planFlowBuild({buildOf(first.value())}, settings, target, BuildOrigin::VariantMainlineUpdated, {"b2", at});
    REQUIRE(again.ok());
    CHECK(std::holds_alternative<BuildRequestExisting>(again.value()));
    CHECK(buildOf(again.value()).id == "b1");
  }

  TEST_CASE("refuses triggers the project did not configure") {
    const auto r = planFlowBuild({}, settings, target, BuildOrigin::WorkBranchSubmitted, {"b1", at});
    REQUIRE_FALSE(r.ok());
    CHECK(r.error().code == "trigger_not_configured");
  }

  TEST_CASE("retries only the latest failed attempt; unknown needs reconciliation first") {
    const Build failed = build(BuildState::Failed);
    const auto retry = planRetry({failed}, failed, {"b2", "2026-09-18T00:00:01.000Z"});
    REQUIRE(retry.ok());
    CHECK(retry.value().retryOf == std::optional<std::string>("b1"));
    const std::string& key = retry.value().dedupeKey;
    CHECK(key.size() >= 7);
    CHECK(key.compare(key.size() - 7, 7, "retry-1") == 0);
    CHECK_FALSE(planRetry({build(BuildState::Unknown)}, build(BuildState::Unknown), {"b2", at}).ok());
  }

  TEST_CASE("records an undeployed Cc build route as not_connected, not requested") {
    CHECK(applyBuildRequestOutcome(build(), ExternalOutcome<AcceptedTrue>{NotConnected{"x"}}, at).state == BuildState::NotConnected);
    CHECK(applyBuildRequestOutcome(build(), ExternalOutcome<AcceptedTrue>{UnknownOutcome{"x"}}, at).state == BuildState::Unknown);
  }
}

TEST_SUITE("build events") {
  BuildEvent ev(double seq, BuildState state) {
    BuildEvent e;
    e.dedupeKey = "k";
    e.projectCode = "KD";
    e.variantId = "v1";
    e.commit = "aaa1111";
    e.seq = seq;
    e.state = state;
    return e;
  }
  int n = 0;
  std::string newId() { return "a" + std::to_string(++n); }

  TEST_CASE("ignores duplicate/stale events and never regresses a terminal state") {
    BuildEvent succeeded = ev(2, BuildState::Succeeded);
    succeeded.artifacts = std::vector<ReportedArtifact>{{"w", ArtifactDelivery::Download, "https://x/y", std::nullopt, std::nullopt}};
    const auto done = applyBuildEvent(build(), succeeded, newId, at);
    REQUIRE(done.ok());
    REQUIRE(std::holds_alternative<BuildEventApplied>(done.value()));
    const Build doneBuild = std::get<BuildEventApplied>(done.value()).build;
    const auto stale = applyBuildEvent(doneBuild, ev(1, BuildState::Running), newId, at);
    REQUIRE(stale.ok());
    CHECK(std::holds_alternative<BuildEventIgnored>(stale.value()));
    const auto late = applyBuildEvent(doneBuild, ev(3, BuildState::Failed), newId, at);
    REQUIRE(late.ok());
    REQUIRE(std::holds_alternative<BuildEventIgnored>(late.value()));
    CHECK(std::get<BuildEventIgnored>(late.value()).reason == "already_terminal");
  }

  TEST_CASE("rejects events describing another commit") {
    BuildEvent other = ev(1, BuildState::Running);
    other.commit = "bbb2222";
    CHECK_FALSE(applyBuildEvent(build(), other, newId, at).ok());
  }
}

TEST_SUITE("result status") {
  Artifact art(const std::string& buildId) {
    Artifact a;
    a.id = "art-" + buildId;
    a.projectCode = "KD";
    a.buildId = buildId;
    a.tideId = "t1";
    a.variantId = "v1";
    a.commit = "x";
    a.platform = "w";
    a.delivery = ArtifactDelivery::Download;
    a.uri = "https://x";
    a.createdAt = at;
    return a;
  }
  Build old() {
    Build b = build(BuildState::Succeeded);
    b.id = "old";
    b.commit = "aaa1111";
    b.requestedAt = "2026-01-01";
    return b;
  }
  Build failedNew() {
    Build b = build(BuildState::Failed);
    b.id = "new";
    b.commit = "bbb2222";
    b.requestedAt = "2026-01-02";
    return b;
  }

  TEST_CASE("a failed target never borrows an older success") {
    const auto s = variantResultStatus({"v1", std::string("bbb2222"), {old(), failedNew()}, {art("old")}});
    CHECK(s.target == TargetResultState::Failed);
    REQUIRE(s.lastPlayable.has_value());
    CHECK_FALSE(s.lastPlayable->isTarget);
    CHECK_FALSE(isResultComplete(s));
  }

  TEST_CASE("success without artifacts is not complete") {
    const auto s = variantResultStatus({"v1", std::string("aaa1111"), {old()}, {}});
    CHECK(s.target == TargetResultState::SucceededWithoutArtifact);
    CHECK_FALSE(isResultComplete(s));
  }

  TEST_CASE("the target commit with artifacts is playable") {
    const auto s = variantResultStatus({"v1", std::string("aaa1111"), {old()}, {art("old")}});
    CHECK(s.target == TargetResultState::Playable);
    REQUIRE(s.lastPlayable.has_value());
    CHECK(s.lastPlayable->isTarget);
  }
}
