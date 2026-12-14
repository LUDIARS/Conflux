#include <doctest/doctest.h>

#include <algorithm>

#include "evolution-streams/application/flow-use-cases.hpp"
#include "evolution-streams/application/project-overview.hpp"
#include "support/fixtures.hpp"
#include "support/seed.hpp"

using namespace conflux;
using namespace conflux::testing;
using namespace conflux::evolution_streams;

namespace {

RevisionDraft revision(const std::string& projectCode, const std::string& variantId, const std::string& intent, GitReference gitRef) {
  return RevisionDraft{projectCode, variantId, intent, "", {}, std::move(gitRef)};
}

project_workspaces::WorkspaceSettingsInput mpSettings() {
  auto s = workspaceInput();
  s.projectCode = "Mp";
  s.name = "Second Project";
  s.ccProjectCode = "Mp";
  return s;
}

}  // namespace

TEST_SUITE("flow use cases") {
  TEST_CASE("refuses flows for a project that is not registered in Cf") {
    auto [deps, gateways, db] = testDeps();
    const auto r = createTide(deps, {"Mp", "a", "x", "y"});
    CHECK(errorCode(r) == "project_not_found");
  }

  TEST_CASE("keeps KD and Mp flows separate") {
    auto [deps, gateways, db] = testDeps();
    const auto kd = seedProject(deps);
    seedProject(deps, {false, mpSettings()});
    const auto r = recordRevision(deps, revision("Mp", kd.variant.id, "x", {"b", std::nullopt}));
    CHECK(errorCode(r) == "variant_not_found");
    const auto kdOverview = unwrap(loadProjectOverview(deps, "KD"));
    CHECK(kdOverview.variants.size() == 1);
  }

  TEST_CASE("overview detail matches the selected graph node") {
    auto [deps, gateways, db] = testDeps();
    const auto s = seedProject(deps);
    unwrap(recordRevision(deps, revision("KD", s.variant.id, "faster", {"evolution/rush/combo/main", COMMIT_A})));
    seedPlayableBuild(deps, s, COMMIT_A);
    const auto o = unwrap(loadProjectOverview(deps, "KD", s.variant.id));
    REQUIRE(o.selected.has_value());
    CHECK(o.selected->variant.id == s.variant.id);
    CHECK(o.selected->result.target == playable_results::TargetResultState::Playable);
    CHECK(std::any_of(o.graph.nodes.begin(), o.graph.nodes.end(), [&](const GraphNode& n) { return nodeId(n) == s.variant.id; }));
  }
}
