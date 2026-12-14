#include <doctest/doctest.h>

#include "cc-management-feed/domain/outcome-signals.hpp"
#include "cc-management-feed/domain/signal-rules.hpp"

using namespace conflux;
using namespace conflux::cc_management_feed;

namespace {
const std::string at = "2026-11-22T00:00:00.000Z";
}  // namespace

TEST_SUITE("outcome signal mapping") {
  TEST_CASE("preserves the saved failure facts and skips an in-progress build") {
    playable_results::Build build;
    build.id = "build-1";
    build.projectCode = "KD";
    build.variantId = "variant-1";
    build.tideId = "tide-1";
    build.commit = "abc123";
    build.state = playable_results::BuildState::Failed;
    build.eventSeq = 2;
    build.origin = playable_results::BuildOrigin::HookReported;
    build.dedupeKey = "job-1";
    build.requestedAt = "2026-11-21T23:00:00.000Z";
    build.updatedAt = at;
    build.failureSummary = "コンパイル\n失敗";
    CHECK(buildSignal(build) == ManagementSignal{"cf:build:build-1", SignalKind::Build, "KD", "variant/variant-1", SignalOrigin::System,
                                                 "failed build-1 (abc123): コンパイル 失敗", at});
    auto running = build;
    running.state = playable_results::BuildState::Running;
    CHECK_FALSE(buildSignal(running).has_value());
  }

  TEST_CASE("keeps each reported origin and clips without splitting a supplementary character") {
    for (const auto origin : {SignalOrigin::Human, SignalOrigin::Ai, SignalOrigin::System}) {
      playable_results::PlaytestResult result;
      result.id = "run-1";
      result.projectCode = "KD";
      result.variantId = "variant-1";
      result.buildId = "build-1";
      result.commit = "abc123";
      result.origin = origin;
      result.summary = "試遊済み";
      result.observedAt = at;
      const auto signal = playtestSignal(result);
      CHECK(signal.origin == origin);
      CHECK(signal.summary == "build-1 (abc123): 試遊済み");
    }
    CHECK(clip(std::string(1998, 'a') + "🎮x") == std::string(1998, 'a') + "…");
    CHECK(clip(std::string(1998, 'a') + "🎮") == std::string(1998, 'a') + "🎮");
  }

  TEST_CASE("reports a closed tide with its closure origin, name and reason (C-26)") {
    evolution_streams::Tide tide;
    tide.id = "tide-1";
    tide.projectCode = "KD";
    tide.slug = "rush";
    tide.title = "速攻";
    tide.concept_ = "短期決着";
    tide.status = evolution_streams::TideStatus::Closed;
    tide.createdAt = at;
    tide.closure = evolution_streams::TideClosure{"面白さが\n伸びない", evolution_streams::ProposalOrigin::Ai, "calliope", at};
    CHECK(tideClosedSignal(tide) == ManagementSignal{"cf:tide-closed:tide-1", SignalKind::TideClosed, "KD", "tide/tide-1", SignalOrigin::Ai,
                                                     "潮流 速攻 (rush) を閉じました: 面白さが 伸びない (calliope)", at});
  }
}
