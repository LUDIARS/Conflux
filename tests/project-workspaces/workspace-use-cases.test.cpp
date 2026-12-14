#include <doctest/doctest.h>

#include "project-workspaces/application/workspace-use-cases.hpp"
#include "support/fixtures.hpp"
#include "support/seed.hpp"

using namespace conflux;
using namespace conflux::testing;
using namespace conflux::project_workspaces;

TEST_SUITE("workspace use cases") {
  TEST_CASE("stores what Cc reported and never claims enabled when Cc is unreachable") {
    auto [deps, gateways, db] = testDeps();
    unwrap(configureWorkspace(deps, workspaceInput()));
    gateways->registryResult = RegistryNotConnected{"ECONNREFUSED"};
    CHECK(std::string(flowObservationState(unwrap(refreshFlowObservation(deps, "KD")).flowObservation)) == "not_connected");
    gateways->registryResult = RegistryFound{true, Json(true)};
    CHECK(std::string(flowObservationState(unwrap(refreshFlowObservation(deps, "KD")).flowObservation)) == "enabled");
  }

  TEST_CASE("keeps KD and Mp settings separate") {
    auto [deps, gateways, db] = testDeps();
    unwrap(configureWorkspace(deps, workspaceInput()));
    auto mp = workspaceInput();
    mp.projectCode = "Mp";
    mp.name = "Second Project";
    mp.ccProjectCode = "Mp";
    mp.spawnDestinations = {};
    unwrap(configureWorkspace(deps, mp));
    REQUIRE(deps.workspaces->get("KD").has_value());
    CHECK(deps.workspaces->get("KD")->spawnDestinations.size() == 1);
    REQUIRE(deps.workspaces->get("Mp").has_value());
    CHECK(deps.workspaces->get("Mp")->spawnDestinations.empty());
  }
}
