#include <doctest/doctest.h>

#include "project-workspaces/domain/flow-observation.hpp"
#include "project-workspaces/domain/workspace-rules.hpp"

using namespace conflux;
using namespace conflux::project_workspaces;
using evolution_streams::BranchNamingPolicy;
using evolution_streams::MainlineNaming;

namespace {

const std::string now = "2026-09-18T00:00:00.000Z";

/** tests/support/fixtures.ts workspaceInput(). */
WorkspaceSettingsInput workspaceInput() {
  WorkspaceSettingsInput in;
  in.projectCode = "KD";
  in.name = "KonbiniDominant";
  in.ccProjectCode = "KD";
  in.branchNaming = BranchNamingPolicy{"evolution", "feature", MainlineNaming::SuffixMain};
  in.spawnDestinations = {SpawnDestination{"discord-kd", SpawnDestinationKind::Discord, "KD Discord", {{"guildId", "g1"}, {"channelId", "c1"}}}};
  in.ratingScale = RatingScale{1, 5, {{"fun", "面白さ"}, {"fit", "コンセプト適合"}}};
  in.build = BuildSettings{{BuildTrigger::VariantMainlineUpdated}, {"windows"}};
  in.deploy = DeploySettings{{"staging"}, {"manager", "director"}};
  in.debugIntake = true;
  return in;
}

}  // namespace

TEST_SUITE("workspace settings") {
  TEST_CASE("starts with an unknown Cf Flow observation, never enabled") {
    const auto r = planWorkspace(std::nullopt, workspaceInput(), now);
    REQUIRE(r.ok());
    CHECK(std::holds_alternative<FlowUnknown>(r.value().flowObservation));
  }

  TEST_CASE("reconfiguring keeps the Cc-owned observation untouched") {
    const auto first = planWorkspace(std::nullopt, workspaceInput(), now);
    REQUIRE(first.ok());
    ProjectWorkspace observed = first.value();
    observed.flowObservation = FlowDisabled{now};
    auto input = workspaceInput();
    input.debugIntake = false;
    const auto again = planWorkspace(observed, input, now);
    REQUIRE(again.ok());
    CHECK(std::holds_alternative<FlowDisabled>(again.value().flowObservation));
  }

  TEST_CASE("requires the address keys Cc needs per destination kind") {
    auto input = workspaceInput();
    input.spawnDestinations = {SpawnDestination{"s", SpawnDestinationKind::Slack, "S", {{"channelId", "c"}}}};
    const auto r = planWorkspace(std::nullopt, input, now);
    REQUIRE_FALSE(r.ok());
    CHECK(r.error().code == "invalid_destination");
  }

  TEST_CASE("rejects an inverted rating scale") {
    auto input = workspaceInput();
    input.ratingScale = RatingScale{5, 1, {{"a", "a"}}};
    CHECK_FALSE(planWorkspace(std::nullopt, input, now).ok());
  }

  TEST_CASE("fills in what was settled when the project says nothing about it") {
    auto rest = workspaceInput();
    rest.branchNaming = std::nullopt;
    rest.ratingScale = std::nullopt;
    rest.build = BuildSettings{{}, {}};
    rest.deploy = DeploySettings{{}, {}};
    const auto r = planWorkspace(std::nullopt, rest, now);
    REQUIRE(r.ok());
    CHECK(r.value().branchNaming == BranchNamingPolicy{"evolution", "feature", MainlineNaming::SuffixMain});
    CHECK(r.value().ratingScale == RatingScale{1, 5, {{"fun", "面白さ"}}});
    CHECK(r.value().build == BuildSettings{{BuildTrigger::VariantMainlineUpdated}, {"web"}});
    CHECK(r.value().deploy.environments == std::vector<std::string>{"試遊"});
    CHECK(requireBranchNaming(r.value()).ok());
  }

  TEST_CASE("keeps what the project did say, and still denies deploying until Cc names a role") {
    const auto r = planWorkspace(std::nullopt, workspaceInput(), now);
    REQUIRE(r.ok());
    REQUIRE(r.value().branchNaming.has_value());
    CHECK(r.value().branchNaming->mainline == MainlineNaming::SuffixMain);
    CHECK(r.value().build.platforms == std::vector<std::string>{"windows"});
    CHECK(r.value().deploy.environments == std::vector<std::string>{"staging"});
    auto input = workspaceInput();
    input.deploy = DeploySettings{{}, {}};
    const auto noRoles = planWorkspace(std::nullopt, input, now);
    REQUIRE(noRoles.ok());
    CHECK(noRoles.value().deploy.managerRoles.empty());
  }

  TEST_CASE("still reports undecided naming for a record written before it was settled") {
    const auto r = planWorkspace(std::nullopt, workspaceInput(), now);
    REQUIRE(r.ok());
    ProjectWorkspace older = r.value();
    older.branchNaming = std::nullopt;
    CHECK_FALSE(requireBranchNaming(older).ok());
  }
}

TEST_SUITE("Cf Flow observation from Cc") {
  TEST_CASE("only a literal true is enabled") {
    CHECK(std::holds_alternative<FlowEnabled>(observeFlowFlag(RegistryFound{true, true}, now)));
    CHECK(std::holds_alternative<FlowDisabled>(observeFlowFlag(RegistryFound{true, false}, now)));
    CHECK(std::holds_alternative<FlowUnknown>(observeFlowFlag(RegistryFound{true, "true"}, now)));
  }

  TEST_CASE("a registry without the field is the undeployed Cc: not connected") {
    CHECK(std::holds_alternative<FlowNotConnected>(observeFlowFlag(RegistryFound{false, nullptr}, now)));
  }

  TEST_CASE("debug intake requires both the opt-in and an enabled observation") {
    const auto r = planWorkspace(std::nullopt, workspaceInput(), now);
    REQUIRE(r.ok());
    CHECK_FALSE(canIngestDebugFeedback(r.value()));
    ProjectWorkspace enabled = r.value();
    enabled.flowObservation = FlowEnabled{now};
    CHECK(canIngestDebugFeedback(enabled));
    enabled.debugIntake = false;
    CHECK_FALSE(canIngestDebugFeedback(enabled));
  }
}
