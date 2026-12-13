#include <doctest/doctest.h>

#include <optional>
#include <string>
#include <tuple>
#include <variant>
#include <vector>

#include "adoption-decisions/domain/decision-rules.hpp"
#include "contracts/admit-debug-post.contract.hpp"
#include "contracts/apply-integration-report.contract.hpp"
#include "contracts/apply-rule-changes.contract.hpp"
#include "contracts/plan-comment.contract.hpp"
#include "contracts/plan-decision.contract.hpp"
#include "contracts/plan-flow-build.contract.hpp"
#include "contracts/plan-workspace.contract.hpp"
#include "contracts/project-flow-graph.contract.hpp"
#include "contracts/summarize-ratings.contract.hpp"
#include "contracts/variant-result-status.contract.hpp"
#include "evolution-streams/domain/flow-graph.hpp"
#include "evolution-streams/domain/flow-rules.hpp"
#include "play-feedback/domain/comment-rules.hpp"
#include "play-feedback/domain/debug-intake.hpp"
#include "play-feedback/domain/rating-rules.hpp"
#include "playable-results/domain/build-requests.hpp"
#include "playable-results/domain/result-status.hpp"
#include "project-workspaces/domain/workspace-rules.hpp"

using namespace conflux;

/**
 * Complements contracts.test.cpp: every remaining predicate (C-2〜C-9, C-11, C-12) is evaluated
 * against the real rule, and against a fabricated violation so it cannot pass vacuously.
 */
namespace {

const std::string at = "2026-09-18T00:00:00.000Z";
const evolution_streams::Stamp stamp{"new", at};
const std::string COMMIT_A = "aaaaaaa1";
const std::string COMMIT_B = "bbbbbbb2";

bool holds(const augur::Verdict& verdict) { return !verdict.has_value(); }
bool violated(const augur::Verdict& verdict) { return verdict.has_value() && !verdict->empty(); }

playable_results::Build build(const std::string& id, const std::string& commit, playable_results::BuildState state,
                              const std::string& requestedAt) {
  playable_results::Build b;
  b.id = id;
  b.projectCode = "KD";
  b.tideId = "t1";
  b.variantId = "v1";
  b.commit = commit;
  b.origin = playable_results::BuildOrigin::VariantMainlineUpdated;
  b.dedupeKey = "cf-build:KD:v1:" + commit;
  b.state = state;
  b.eventSeq = 0;
  b.requestedAt = requestedAt;
  b.updatedAt = requestedAt;
  return b;
}

playable_results::Artifact artifact(const std::string& id, const playable_results::Build& b) {
  playable_results::Artifact a;
  a.id = id;
  a.projectCode = "KD";
  a.buildId = b.id;
  a.tideId = "t1";
  a.variantId = "v1";
  a.commit = b.commit;
  a.platform = "web";
  a.delivery = playable_results::ArtifactDelivery::Download;
  a.uri = "https://example.invalid/" + id;
  a.createdAt = at;
  return a;
}

}  // namespace

TEST_SUITE("contract predicates hold for the domain rules") {
  TEST_CASE("C-2 stale rule changes are rejected") {
    using namespace conflux::evolution_streams;
    const std::vector<RuleEntry> rules{{"turn-limit", "10"}};
    for (const std::vector<RuleChange>& changes :
         {std::vector<RuleChange>{{"turn-limit", "12", "8"}}, std::vector<RuleChange>{{"turn-limit", "10", "8"}}}) {
      CHECK(holds(contracts::apply_rule_changes_checks.post(applyRuleChanges(rules, changes), rules, changes)));
    }
    const std::vector<RuleChange> stale{{"turn-limit", "12", "8"}};
    const Result<std::vector<RuleEntry>> applied(std::vector<RuleEntry>{{"turn-limit", "8"}});
    CHECK(violated(contracts::apply_rule_changes_checks.post(applied, rules, stale)));
  }

  TEST_CASE("C-3 branch and merge edges survive the projection") {
    using namespace conflux::evolution_streams;
    const std::vector<Tide> tides{{"t1", "KD", "rush", "速攻", "c", std::nullopt, std::nullopt, at}};
    Variant base;
    base.projectCode = "KD";
    base.tideId = "t1";
    base.concept_ = "c";
    base.createdAt = at;
    Variant v1 = base;
    v1.id = "v1";
    v1.slug = "a";
    v1.title = "A";
    Variant v2 = base;
    v2.id = "v2";
    v2.slug = "b";
    v2.title = "B";
    v2.branchedFrom = BranchPoint{"v1", COMMIT_A};
    const FlowGraphInput input{tides, {v1, v2}, {MergeMark{"v2", IntegrationMark::Awaiting}}, std::nullopt};
    CHECK(holds(contracts::project_flow_graph_checks.post(projectFlowGraph(input), input)));
    CHECK(violated(contracts::project_flow_graph_checks.post(FlowGraph{}, input)));
  }

  TEST_CASE("C-4 AI summaries stay distinguishable from human comments") {
    using namespace conflux::play_feedback;
    Comment human;
    human.id = "c1";
    human.projectCode = "KD";
    human.tideId = "t1";
    human.variantId = "v1";
    human.author = HumanAuthor{"試遊者"};
    human.body = "楽しい";
    human.source = CommentSource::CfUi;
    human.createdAt = at;
    CommentDraft humanDraft;
    humanDraft.projectCode = "KD";
    humanDraft.variantId = "v1";
    humanDraft.author = HumanAuthor{"試遊者"};
    humanDraft.body = "楽しい";
    humanDraft.source = CommentSource::CfUi;
    CommentDraft aiDraft = humanDraft;
    aiDraft.author = AiSummaryAuthor{"claude", {"c1"}};
    aiDraft.body = "要約";
    aiDraft.source = CommentSource::Ai;
    CommentDraft aiAsUi = aiDraft;
    aiAsUi.source = CommentSource::CfUi;
    CommentDraft humanAsAi = humanDraft;
    humanAsAi.source = CommentSource::Ai;
    const CommentContext ctx{{"v1", "KD", "t1"}, std::nullopt, std::nullopt, {human}};
    for (const auto& draft : {humanDraft, aiDraft, aiAsUi, humanAsAi}) {
      CHECK(holds(contracts::plan_comment_checks.post(planComment(ctx, draft, stamp), ctx, draft, stamp)));
    }
    Comment unmarkedComment = human;
    unmarkedComment.id = "c2";
    unmarkedComment.body = "要約";
    const Result<Comment> unmarked(unmarkedComment);
    CHECK(violated(contracts::plan_comment_checks.post(unmarked, ctx, aiDraft, stamp)));
  }

  TEST_CASE("C-5 debug posts need open intake and keep the claimed build") {
    using namespace conflux::play_feedback;
    const VariantFacts variantFacts{"v1", "KD", "t1"};
    const DebugBuildClaim claim{"KD", "v1", "b1", COMMIT_A};
    const BuildFacts buildFacts{"b1", "KD", "v1", COMMIT_A};
    DebugBuildClaim otherCommit = claim;
    otherCommit.commit = COMMIT_B;
    for (const auto& input : {DebugPostInput{false, variantFacts, buildFacts, claim}, DebugPostInput{true, variantFacts, buildFacts, claim},
                              DebugPostInput{true, variantFacts, buildFacts, otherCommit}}) {
      CHECK(holds(contracts::admit_debug_post_checks.post(admitDebugPost(input), input)));
    }
    const DebugPostInput closed{false, variantFacts, buildFacts, claim};
    const Result<AdmittedDebugPost> admitted(AdmittedDebugPost{variantFacts, {"b1", COMMIT_A}});
    CHECK(violated(contracts::admit_debug_post_checks.post(admitted, closed)));
  }

  TEST_CASE("C-6 only the current build is labelled current") {
    using namespace conflux::play_feedback;
    const project_workspaces::RatingScale scale{1, 5, {{"fun", "楽しさ"}}};
    const auto rating = [&](const std::string& id, const std::string& buildId, const std::string& commit) {
      Rating r;
      r.id = id;
      r.projectCode = "KD";
      r.tideId = "t1";
      r.variantId = "v1";
      r.playedBuild = {buildId, commit};
      r.rater = "p";
      r.scores = {{"fun", 4}};
      r.scale = scale;
      r.source = CommentSource::CfUi;
      r.createdAt = at;
      return r;
    };
    const std::vector<Rating> ratings{rating("r1", "b-old", COMMIT_A), rating("r2", "b-new", COMMIT_B)};
    for (const std::optional<std::string>& current : {std::optional<std::string>("b-new"), std::optional<std::string>("b-old"),
                                                       std::optional<std::string>()}) {
      CHECK(holds(contracts::summarize_ratings_checks.post(summarizeRatings(ratings, current), ratings, current)));
    }
    const std::vector<BuildRatingSummary> mislabelled{{"b-old", COMMIT_A, 1, {{"fun", 4}}, true}};
    CHECK(violated(contracts::summarize_ratings_checks.post(mislabelled, ratings, std::optional<std::string>("b-new"))));
  }

  TEST_CASE("C-7 adoption needs a playable artifact of the chosen commit and a reason") {
    using namespace conflux::adoption_decisions;
    const DecisionVariant variant{"v1", "KD", "t1"};
    const DecisionDraft draft{"KD", "v1", Verdict::Adopted, COMMIT_A, "軸に合う", "dir", {}, std::nullopt};
    DecisionDraft declined = draft;
    declined.verdict = Verdict::Declined;
    declined.reason = " ";
    const std::vector<std::pair<DecisionContext, DecisionDraft>> cases{
        {DecisionContext{variant, std::nullopt}, draft},
        {DecisionContext{variant, PlayableEvidence{COMMIT_B, "b2", {"x"}}}, draft},
        {DecisionContext{variant, PlayableEvidence{COMMIT_A, "b1", {"x"}}}, draft},
        {DecisionContext{variant, std::nullopt}, declined},
    };
    for (const auto& [ctx, d] : cases) {
      CHECK(holds(contracts::plan_decision_checks.post(planDecision(ctx, d, stamp), ctx, d, stamp)));
    }
    const auto fabricated = planDecision({variant, PlayableEvidence{COMMIT_A, "b1", {"x"}}}, draft, stamp);
    REQUIRE(fabricated.ok());
    CHECK(violated(contracts::plan_decision_checks.post(fabricated, DecisionContext{variant, std::nullopt}, draft, stamp)));
  }

  TEST_CASE("C-8 integrated only from an adopted decision and a matching report") {
    using namespace conflux::adoption_decisions;
    AdoptionDecision adopted;
    adopted.id = "d1";
    adopted.projectCode = "KD";
    adopted.tideId = "t1";
    adopted.variantId = "v1";
    adopted.verdict = Verdict::Adopted;
    adopted.target = {COMMIT_A, "b1", {"x"}};
    adopted.reason = "r";
    adopted.decidedBy = "dir";
    adopted.integration = IntegrationAwaiting{};
    adopted.decidedAt = at;
    AdoptionDecision declined = adopted;
    declined.id = "d2";
    declined.verdict = Verdict::Declined;
    declined.integration = IntegrationNotApplicable{};
    const IntegrationReport report{"d1", IntegrationSource::Revisor, COMMIT_A, IntegrationOutcome::Integrated, "pr-1", std::nullopt};
    IntegrationReport otherCommit = report;
    otherCommit.commit = COMMIT_B;
    IntegrationReport failed = report;
    failed.outcome = IntegrationOutcome::Failed;
    const std::vector<std::pair<AdoptionDecision, IntegrationReport>> cases{
        {adopted, report}, {adopted, otherCommit}, {declined, report}, {adopted, failed}};
    for (const auto& [decision, r] : cases) {
      CHECK(holds(contracts::apply_integration_report_checks.post(applyIntegrationReport(decision, r, at), decision, r, at)));
    }
    AdoptionDecision forgedDecision = adopted;
    forgedDecision.integration = IntegrationIntegrated{IntegrationSource::Revisor, "pr-1", at};
    const Result<AdoptionDecision> forged(forgedDecision);
    CHECK(violated(contracts::apply_integration_report_checks.post(forged, adopted, otherCommit, at)));
  }

  TEST_CASE("C-9 configuring Cf never changes the Cc-owned observation") {
    using namespace conflux::project_workspaces;
    WorkspaceSettingsInput input;
    input.projectCode = "KD";
    input.name = "Kuzu";
    input.ccProjectCode = "KD";
    input.build = {{BuildTrigger::VariantMainlineUpdated}, {"web"}};
    input.deploy = {{}, {}};
    input.debugIntake = true;
    const std::optional<ProjectWorkspace> none;
    const auto created = planWorkspace(none, input, at);
    CHECK(holds(contracts::plan_workspace_checks.post(created, none, input, at)));
    REQUIRE(created.ok());
    ProjectWorkspace enabled = created.value();
    enabled.flowObservation = FlowEnabled{at};
    const std::optional<ProjectWorkspace> existing = enabled;
    WorkspaceSettingsInput renamed = input;
    renamed.name = "新しい名前";
    CHECK(holds(contracts::plan_workspace_checks.post(planWorkspace(existing, renamed, at), existing, renamed, at)));
    CHECK(violated(contracts::plan_workspace_checks.post(Result<ProjectWorkspace>(enabled), none, input, at)));
    CHECK(violated(contracts::plan_workspace_checks.post(created, existing, input, at)));
  }

  TEST_CASE("C-11 playable and target labels only for the target commit") {
    using namespace conflux::playable_results;
    const Build old = build("b1", COMMIT_A, BuildState::Succeeded, "2026-09-17T00:00:00.000Z");
    const Build failed = build("b2", COMMIT_B, BuildState::Failed, "2026-09-18T00:00:00.000Z");
    const std::vector<Artifact> artifacts{artifact("a1", old)};
    for (const std::optional<std::string>& targetCommit : {std::optional<std::string>(COMMIT_B), std::optional<std::string>(COMMIT_A),
                                                           std::optional<std::string>()}) {
      const VariantResultInput input{"v1", targetCommit, {old, failed}, artifacts};
      CHECK(holds(contracts::variant_result_status_checks.post(variantResultStatus(input), input)));
    }
    const VariantResultInput input{"v1", COMMIT_B, {old, failed}, artifacts};
    const VariantResultStatus borrowed{COMMIT_B, TargetResultState::Playable, old, artifacts, std::nullopt};
    CHECK(violated(contracts::variant_result_status_checks.post(borrowed, input)));
  }

  TEST_CASE("C-12 repeated triggers return the existing build") {
    using namespace conflux::playable_results;
    const project_workspaces::BuildSettings settings{{project_workspaces::BuildTrigger::VariantMainlineUpdated}, {"web"}};
    const BuildTarget target{"KD", "t1", "v1", COMMIT_A};
    const BuildOrigin origin = BuildOrigin::VariantMainlineUpdated;
    const std::vector<Build> none;
    const auto first = planFlowBuild(none, settings, target, origin, stamp);
    CHECK(holds(contracts::plan_flow_build_checks.post(first, none, settings, target, origin, stamp)));
    REQUIRE(first.ok());
    const std::vector<Build> existing{buildOf(first.value())};
    const auto again = planFlowBuild(existing, settings, target, origin, stamp);
    CHECK((again.ok() && std::holds_alternative<BuildRequestExisting>(again.value())));
    CHECK(holds(contracts::plan_flow_build_checks.post(again, existing, settings, target, origin, stamp)));
    CHECK(violated(contracts::plan_flow_build_checks.post(first, existing, settings, target, origin, stamp)));
  }
}
