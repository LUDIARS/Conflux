#include <doctest/doctest.h>

#include <string>

#include "adoption-decisions/domain/model.hpp"
#include "cc-management-feed/domain/model.hpp"
#include "evolution-streams/domain/model.hpp"
#include "flow-isolation/domain/selection-record.hpp"
#include "implementation-requests/domain/model.hpp"
#include "play-feedback/domain/model.hpp"
#include "playable-results/domain/model.hpp"
#include "playable-results/domain/playtest-result.hpp"
#include "project-workspaces/domain/model.hpp"

// Every stored record type must read the rows the TypeScript service wrote to
// data/conflux-state.json and write them back unchanged: same keys, absent optionals stay absent,
// union discriminants keep their spelling, and numbers keep their JS form (4, not 4.0).

using namespace conflux;

namespace {

/** Rows written in the type's declaration order must come back byte-identical. */
template <class T>
void roundTrip(const char* text) {
  const Json row = Json::parse(text);
  const T parsed = row.get<T>();
  const Json back = parsed;
  INFO(text);
  CHECK(back.dump() == row.dump());
  CHECK(back.get<T>() == parsed);
}

/** Rows whose key order came from a TS object spread compare as JSON values (key order aside). */
template <class T>
void roundTripValue(const char* text) {
  const Json row = Json::parse(text);
  const Json back = row.get<T>();
  INFO(text);
  CHECK(nlohmann::json::parse(back.dump()) == nlohmann::json::parse(row.dump()));
}

}  // namespace

TEST_SUITE("stored records keep the TypeScript JSON shape") {
  TEST_CASE("ProjectWorkspace") {
    using project_workspaces::ProjectWorkspace;
    roundTrip<ProjectWorkspace>(R"({"id":"KD","projectCode":"KD","name":"KonbiniDominant","ccProjectCode":"KD",
      "branchNaming":{"evolutionPrefix":"evolution","workPrefix":"feature","mainline":"suffix-main"},
      "spawnDestinations":[{"id":"discord-kd","kind":"discord","label":"KD Discord","address":{"guildId":"g1","channelId":"c1"}},
        {"id":"sub","kind":"subsidiary","label":"子会社","address":{"0":"zero","subsidiaryId":"s1"}}],
      "ratingScale":{"min":1,"max":5,"items":[{"key":"fun","label":"面白さ"}]},
      "build":{"triggers":["variant-mainline-updated","work-branch-submitted"],"platforms":["web"]},
      "deploy":{"environments":["試遊"],"managerRoles":[]},"debugIntake":true,
      "autonomousAdoption":{"enabled":true,"maxActiveVariants":3,"minPlaytests":3,"minRatings":3,"minRatingScore":0.75,"maxCriticalBugs":0,"maxFailureRate":0.2},
      "flowObservation":{"state":"enabled","observedAt":"2026-09-18T00:00:00.000Z"},
      "createdAt":"2026-09-18T00:00:00.000Z","updatedAt":"2026-09-19T00:00:00.000Z"})");
    // Legacy record: no naming, no rating scale, no autonomous policy; observation never queried.
    roundTrip<ProjectWorkspace>(R"({"id":"Mp","projectCode":"Mp","name":"M","ccProjectCode":"MP2","spawnDestinations":[],
      "build":{"triggers":[],"platforms":[]},"deploy":{"environments":[],"managerRoles":[]},"debugIntake":false,
      "flowObservation":{"state":"unknown","reason":"Cc 未照会"},"createdAt":"2026-09-01T00:00:00.000Z","updatedAt":"2026-09-01T00:00:00.000Z"})");
    roundTrip<ProjectWorkspace>(R"({"id":"Mp","projectCode":"Mp","name":"M","ccProjectCode":"Mp","spawnDestinations":[],
      "build":{"triggers":["variant-mainline-updated"],"platforms":["web"]},"deploy":{"environments":["試遊"],"managerRoles":["manager"]},
      "debugIntake":true,"flowObservation":{"state":"not_connected","observedAt":"2026-09-02T00:00:00.000Z","reason":"Cc の project_codes に conflux_flow が未配備"},
      "createdAt":"2026-09-01T00:00:00.000Z","updatedAt":"2026-09-02T00:00:00.000Z"})");
    roundTrip<ProjectWorkspace>(R"({"id":"Mp","projectCode":"Mp","name":"M","ccProjectCode":"Mp","spawnDestinations":[],
      "build":{"triggers":[],"platforms":[]},"deploy":{"environments":[],"managerRoles":[]},
      "debugIntake":true,"flowObservation":{"state":"disabled","observedAt":"2026-09-02T00:00:00.000Z"},
      "createdAt":"2026-09-01T00:00:00.000Z","updatedAt":"2026-09-02T00:00:00.000Z"})");
  }

  TEST_CASE("Tide") {
    using evolution_streams::Tide;
    // Legacy row written before tides could be closed: no status.
    roundTrip<Tide>(R"({"id":"tide_1","projectCode":"KD","slug":"rush","title":"速攻","concept":"短期決着","createdAt":"2026-09-18T00:00:00.000Z"})");
    roundTrip<Tide>(R"({"id":"tide_2","projectCode":"KD","slug":"slow","title":"持久","concept":"c","status":"open","createdAt":"2026-09-18T00:00:00.000Z"})");
    roundTrip<Tide>(R"({"id":"tide_3","projectCode":"KD","slug":"x","title":"x","concept":"c","status":"closed",
      "closure":{"reason":"伸びない","origin":"ai","closedBy":"calliope","closedAt":"2026-12-13T00:00:00.000Z"},"createdAt":"2026-09-18T00:00:00.000Z"})");
    // planTideClosure spreads the tide, so TS appends closure after createdAt.
    roundTripValue<Tide>(R"({"id":"tide_3","projectCode":"KD","slug":"x","title":"x","concept":"c","status":"closed","createdAt":"2026-09-18T00:00:00.000Z",
      "closure":{"reason":"伸びない","origin":"human","closedBy":"director","closedAt":"2026-12-13T00:00:00.000Z"}})");
  }

  TEST_CASE("Variant") {
    using evolution_streams::Variant;
    roundTrip<Variant>(R"({"id":"variant_1","projectCode":"KD","tideId":"tide_1","slug":"combo","title":"コンボ","concept":"c",
      "rules":[{"key":"turn-limit","text":"10"},{"key":"bonus","text":"+1"}],"createdAt":"2026-09-18T00:00:00.000Z"})");
    roundTrip<Variant>(R"({"id":"variant_2","projectCode":"KD","tideId":"tide_1","slug":"guard","title":"ガード","concept":"c","rules":[],
      "branchedFrom":{"variantId":"variant_1","commit":"abc1234"},"createdAt":"2026-09-18T00:00:00.000Z"})");
    roundTrip<Variant>(R"({"id":"variant_3","projectCode":"KD","tideId":"tide_1","slug":"p-1","title":"提案","concept":"要約","rules":[],
      "branchedFrom":{"variantId":"variant_1"},"proposal":{"id":"di-1","origin":"system","evidence":["run-1","run-2"]},"createdAt":"2026-09-18T00:00:00.000Z"})");
  }

  TEST_CASE("Revision") {
    using evolution_streams::Revision;
    roundTrip<Revision>(R"({"id":"revision_1","projectCode":"KD","tideId":"tide_1","variantId":"variant_1","intent":"短く","summary":"",
      "ruleChanges":[{"key":"turn-limit","before":"10","after":"8"},{"key":"bonus","after":"+1"},{"key":"old","before":"x"}],
      "gitRef":{"branch":"evolution/rush/combo/main","commit":"aaaaaaa1111111"},"createdAt":"2026-09-18T00:00:01.000Z"})");
    roundTrip<Revision>(R"({"id":"revision_2","projectCode":"KD","tideId":"tide_1","variantId":"variant_1","intent":"i","summary":"s",
      "ruleChanges":[],"gitRef":{"branch":"b"},"createdAt":"2026-09-18T00:00:02.000Z"})");
  }

  TEST_CASE("Comment") {
    using play_feedback::Comment;
    roundTrip<Comment>(R"({"id":"comment_1","projectCode":"KD","tideId":"tide_1","variantId":"variant_1","author":{"kind":"human","name":"tester"},
      "body":"楽しい","source":"cf-ui","createdAt":"2026-09-18T00:00:00.000Z"})");
    roundTrip<Comment>(R"({"id":"comment_2","projectCode":"KD","tideId":"tide_1","variantId":"variant_1","revisionId":"revision_1","parentId":"comment_1",
      "author":{"kind":"human","name":"p"},"body":"重い","source":"debug-screen","playedBuild":{"buildId":"build_1","commit":"aaaaaaa1111111"},
      "createdAt":"2026-09-18T00:00:01.000Z"})");
    roundTrip<Comment>(R"({"id":"comment_3","projectCode":"KD","tideId":"tide_1","variantId":"variant_1",
      "author":{"kind":"ai-summary","agent":"claude","sourceCommentIds":["comment_1","comment_2"]},"body":"要約","source":"ai","createdAt":"2026-09-18T00:00:02.000Z"})");
  }

  TEST_CASE("Rating") {
    using play_feedback::Rating;
    roundTrip<Rating>(R"({"id":"rating_1","projectCode":"KD","tideId":"tide_1","variantId":"variant_1",
      "playedBuild":{"buildId":"build_1","commit":"aaaaaaa1111111"},"rater":"p","scores":{"7":2,"fun":4,"fit":3},
      "scale":{"min":1,"max":5,"items":[{"key":"7","label":"七"},{"key":"fun","label":"面白さ"},{"key":"fit","label":"適合"}]},
      "source":"debug-screen","createdAt":"2026-09-18T00:00:00.000Z"})");
    // planRating spreads the draft, so TS wrote source before scale.
    roundTripValue<Rating>(R"({"id":"rating_2","projectCode":"KD","tideId":"tide_1","variantId":"variant_1",
      "playedBuild":{"buildId":"build_1","commit":"c"},"rater":"p","scores":{"fun":2.5},"source":"cf-ui",
      "scale":{"min":0,"max":10,"items":[{"key":"fun","label":"f"}]},"createdAt":"2026-09-18T00:00:00.000Z"})");
  }

  TEST_CASE("AdoptionDecision") {
    using adoption_decisions::AdoptionDecision;
    // Manual decision recorded before origin was stored.
    roundTrip<AdoptionDecision>(R"({"id":"decision_1","projectCode":"KD","tideId":"tide_1","variantId":"variant_1","verdict":"adopted",
      "target":{"commit":"aaaaaaa1111111","buildId":"build_1","artifactIds":["artifact_1","artifact_2"]},"reason":"軸に合う","decidedBy":"dir",
      "relatedCommentIds":["comment_1"],"ratingDigest":"fun 4.5","integration":{"state":"awaiting"},"decidedAt":"2026-09-18T00:00:00.000Z"})");
    roundTrip<AdoptionDecision>(R"({"id":"decision_2","projectCode":"KD","tideId":"tide_1","variantId":"variant_1","verdict":"held",
      "target":{"artifactIds":[]},"reason":"計測済み試遊が不足（1/3 件）","decidedBy":"Conflux autonomous adoption","origin":"system",
      "automation":{"verdict":"hold","fingerprint":"fp","playtestIds":["run-1"],"ratingIds":[]},"relatedCommentIds":[],
      "integration":{"state":"not_applicable"},"decidedAt":"2026-09-18T00:00:00.000Z"})");
    roundTrip<AdoptionDecision>(R"({"id":"decision_3","projectCode":"KD","tideId":"tide_1","variantId":"variant_1","verdict":"adopted",
      "target":{"commit":"c1","artifactIds":[]},"reason":"r","decidedBy":"d","origin":"human","relatedCommentIds":[],
      "integration":{"state":"integrated","source":"revisor","ref":"pr-1","reportedAt":"2026-09-19T00:00:00.000Z"},"decidedAt":"2026-09-18T00:00:00.000Z"})");
    roundTrip<AdoptionDecision>(R"({"id":"decision_4","projectCode":"KD","tideId":"tide_1","variantId":"variant_1","verdict":"declined",
      "target":{"artifactIds":[]},"reason":"r","decidedBy":"d","origin":"ai","relatedCommentIds":[],
      "integration":{"state":"integration_failed","source":"github","detail":"conflict","reportedAt":"2026-09-19T00:00:00.000Z"},"decidedAt":"2026-09-18T00:00:00.000Z"})");
  }

  TEST_CASE("ImplementationRequest") {
    using implementation_requests::ImplementationRequest;
    roundTrip<ImplementationRequest>(R"({"id":"request_1","projectCode":"KD","tideId":"tide_1","variantId":"variant_1","destinationId":"discord-kd",
      "title":"短縮","brief":"ターンを短く","task":"shorter-turns","sourceCommentIds":["comment_1"],
      "selection":{"projectCode":"KD","tide":"rush","variant":"combo","baseBranch":"evolution/rush/combo/main","workBranch":"feature/rush/combo/shorter-turns"},
      "idempotencyKey":"cf-spawn:KD:variant_1:shorter-turns","requestedBy":"dir","state":"spawned","ccSessionId":"sess-1","ccRunId":"run-1",
      "harnessSelection":"not_connected","attempts":[{"at":"2026-09-18T00:00:01.000Z","result":"unknown","detail":"timeout"},
      {"at":"2026-09-18T00:00:02.000Z","result":"reconciled_found"}],"createdAt":"2026-09-18T00:00:00.000Z","updatedAt":"2026-09-18T00:00:02.000Z"})");
    roundTrip<ImplementationRequest>(R"({"id":"request_2","projectCode":"KD","tideId":"tide_1","variantId":"variant_1","destinationId":"d",
      "title":"t","brief":"b","task":"x","sourceCommentIds":[],
      "selection":{"projectCode":"KD","tide":"rush","variant":"combo","baseBranch":"evolution/rush/combo","workBranch":"feature/rush/combo/x"},
      "idempotencyKey":"cf-spawn:KD:variant_1:x","requestedBy":"r","state":"pending","attempts":[],
      "createdAt":"2026-09-18T00:00:00.000Z","updatedAt":"2026-09-18T00:00:00.000Z"})");
  }

  TEST_CASE("SelectionRecord") {
    using flow_isolation::SelectionRecord;
    roundTrip<SelectionRecord>(R"({"id":"selection_1","projectCode":"KD","sessionId":"sess-1","variantId":"variant_1",
      "selection":{"projectCode":"KD","tide":"rush","variant":"combo","baseBranch":"evolution/rush/combo/main","workBranch":"feature/rush/combo/faster"},
      "state":"rejected","detail":"409: conflict","requestedAt":"2026-09-18T00:00:00.000Z"})");
    roundTrip<SelectionRecord>(R"({"id":"selection_2","projectCode":"KD","sessionId":"sess-2","variantId":"variant_1",
      "selection":{"projectCode":"KD","tide":"rush","variant":"combo","baseBranch":"b","workBranch":"w"},"state":"selected","requestedAt":"2026-09-18T00:00:00.000Z"})");
  }

  TEST_CASE("Build") {
    using playable_results::Build;
    roundTrip<Build>(R"({"id":"build_2","projectCode":"KD","tideId":"tide_1","variantId":"variant_1","commit":"aaaaaaa1111111","origin":"manual-retry",
      "dedupeKey":"cf-build:KD:variant_1:aaaaaaa1111111:retry-1","retryOf":"build_1","state":"failed","eventSeq":3,"logUri":"https://ci/log/3",
      "failureSummary":"コンパイル失敗","requestedAt":"2026-09-18T00:00:00.000Z","updatedAt":"2026-09-18T00:01:00.000Z"})");
    roundTrip<Build>(R"({"id":"build_1","projectCode":"KD","tideId":"tide_1","variantId":"variant_1","commit":"aaaaaaa1111111","origin":"variant-mainline-updated",
      "dedupeKey":"cf-build:KD:variant_1:aaaaaaa1111111","state":"requested","eventSeq":0,"requestedAt":"2026-09-18T00:00:00.000Z","updatedAt":"2026-09-18T00:00:00.000Z"})");
    // applyBuildEvent spreads the build, so TS appends logUri after updatedAt when it was absent.
    roundTripValue<Build>(R"({"id":"build_3","projectCode":"KD","tideId":"tide_1","variantId":"variant_1","commit":"abc1234","origin":"hook-reported",
      "dedupeKey":"job-1","state":"succeeded","eventSeq":2,"requestedAt":"2026-09-18T00:00:00.000Z","updatedAt":"2026-09-18T00:02:00.000Z","logUri":"https://ci/log"})");
  }

  TEST_CASE("Artifact") {
    using playable_results::Artifact;
    roundTrip<Artifact>(R"({"id":"artifact_1","projectCode":"KD","buildId":"build_1","tideId":"tide_1","variantId":"variant_1","commit":"aaaaaaa1111111",
      "platform":"web","delivery":"deployable","uri":"https://cdn/x/index.html","sha256":"0123abcd","sizeBytes":104857600,"createdAt":"2026-09-18T00:00:00.000Z"})");
    roundTrip<Artifact>(R"({"id":"artifact_2","projectCode":"KD","buildId":"build_1","tideId":"tide_1","variantId":"variant_1","commit":"aaaaaaa1111111",
      "platform":"windows","delivery":"download","uri":"https://cdn/x.zip","createdAt":"2026-09-18T00:00:00.000Z"})");
  }

  TEST_CASE("PlaytestResult") {
    using playable_results::PlaytestResult;
    roundTrip<PlaytestResult>(R"({"id":"run-1","projectCode":"KD","variantId":"variant_1","buildId":"build_1","commit":"aaaaaaa1111111","origin":"ai",
      "summary":"クリア","observedAt":"2026-09-18T00:00:00.000Z","outcome":"failed","criticalBug":false})");
    roundTrip<PlaytestResult>(R"({"id":"run-2","projectCode":"KD","variantId":"variant_1","buildId":"build_1","commit":"aaaaaaa1111111","origin":"human",
      "summary":"感想のみ","observedAt":"2026-09-18T00:00:00.000Z"})");
  }

  TEST_CASE("Deployment") {
    using playable_results::Deployment;
    roundTrip<Deployment>(R"({"id":"deployment_1","projectCode":"KD","artifactId":"artifact_1","buildId":"build_1","variantId":"variant_1",
      "environment":"試遊","actorId":"u1","actorRoles":["manager"],"state":"requested","requestedAt":"2026-09-18T00:00:00.000Z","updatedAt":"2026-09-18T00:00:00.000Z"})");
    roundTrip<Deployment>(R"({"id":"deployment_2","projectCode":"KD","artifactId":"artifact_1","buildId":"build_1","variantId":"variant_1",
      "environment":"staging","actorId":"u1","actorRoles":[],"state":"unknown","detail":"timeout","requestedAt":"2026-09-18T00:00:00.000Z","updatedAt":"2026-09-18T00:00:05.000Z"})");
  }

  TEST_CASE("OutboxEntry") {
    using cc_management_feed::OutboxEntry;
    roundTrip<OutboxEntry>(R"({"id":"cf:comment:comment_1","projectCode":"KD","signal":{"eventKey":"cf:comment:comment_1","kind":"ai-summary",
      "projectCode":"KD","targetKey":"variant/variant_1","origin":"ai","summary":"claude: 要約","observedAt":"2026-09-18T00:00:00.000Z"},
      "status":"pending","attempts":2,"nextAttemptAt":"2026-09-18T00:00:30.000Z","lastResult":"結果不明: timeout",
      "createdAt":"2026-09-18T00:00:00.000Z","updatedAt":"2026-09-18T00:00:15.000Z"})");
    roundTrip<OutboxEntry>(R"j({"id":"cf:tide-closed:tide_1","projectCode":"KD","signal":{"eventKey":"cf:tide-closed:tide_1","kind":"tide-closed",
      "projectCode":"KD","targetKey":"tide/tide_1","origin":"human","summary":"潮流 x (x) を閉じました: r (d)","observedAt":"2026-09-18T00:00:00.000Z"},
      "status":"pending","attempts":0,"nextAttemptAt":"2026-09-18T00:00:00.000Z","createdAt":"2026-09-18T00:00:00.000Z","updatedAt":"2026-09-18T00:00:00.000Z"})j");
  }

  TEST_CASE("unknown discriminants and enum spellings are refused, not guessed") {
    CHECK_THROWS(Json::parse(R"({"state":"maybe"})").get<adoption_decisions::IntegrationStatus>());
    CHECK_THROWS(Json::parse(R"({"kind":"robot","name":"x"})").get<play_feedback::CommentAuthor>());
    CHECK_THROWS(Json::parse(R"({"state":"on","observedAt":"t"})").get<project_workspaces::FlowObservation>());
    CHECK_THROWS(Json(Json::parse(R"("sometimes")")).get<playable_results::BuildState>());
  }
}
