#include <doctest/doctest.h>

#include <algorithm>

#include "evolution-streams/application/flow-use-cases.hpp"
#include "playable-results/application/build-use-cases.hpp"
#include "playable-results/application/deploy-use-cases.hpp"
#include "playable-results/application/flow-trigger.hpp"
#include "support/fixtures.hpp"
#include "support/seed.hpp"

using namespace conflux;
using namespace conflux::testing;
using namespace conflux::playable_results;

namespace {

evolution_streams::RevisionDraft revision(const std::string& variantId, const std::string& branch, const std::string& commit) {
  return evolution_streams::RevisionDraft{"KD", variantId, "i", "", {}, {branch, commit}};
}

}  // namespace

TEST_SUITE("build use cases") {
  TEST_CASE("a mainline revision asks Cc to build its commit once, even if hooks repeat") {
    auto [deps, gateways, db] = testDeps();
    const auto s = seedProject(deps);
    gateways->buildOutcome = Accepted<AcceptedTrue>{};
    const auto rev = unwrap(evolution_streams::recordRevision(deps, revision(s.variant.id, "evolution/rush/combo/main", COMMIT_A)));
    const auto first = unwrap(onRevisionRecorded(deps, rev));
    CHECK(std::holds_alternative<TriggerRequested>(first));
    unwrap(requestFlowBuild(deps, {"KD", s.variant.id, COMMIT_A, BuildOrigin::VariantMainlineUpdated}));
    CHECK(gateways->calls.build.size() == 1);
    REQUIRE_FALSE(gateways->calls.build.empty());
    CHECK(gateways->calls.build[0].branch == "evolution/rush/combo/main");
  }

  TEST_CASE("a revision on a work branch does not trigger a mainline build") {
    auto [deps, gateways, db] = testDeps();
    const auto s = seedProject(deps);
    const auto rev = unwrap(evolution_streams::recordRevision(deps, revision(s.variant.id, "feature/rush/combo/x", COMMIT_A)));
    CHECK(std::holds_alternative<TriggerSkipped>(unwrap(onRevisionRecorded(deps, rev))));
    CHECK(gateways->calls.build.empty());
  }

  TEST_CASE("shows an undeployed build route as not_connected and allows an explicit retry") {
    auto [deps, gateways, db] = testDeps();
    const auto s = seedProject(deps);
    const auto b = unwrap(requestFlowBuild(deps, {"KD", s.variant.id, COMMIT_A, BuildOrigin::VariantMainlineUpdated}));
    CHECK(b.state == BuildState::NotConnected);
    const auto retry = unwrap(retryBuild(deps, {"KD", b.id}));
    CHECK(retry.retryOf == b.id);
    CHECK(gateways->calls.build.size() == 2);
  }

  TEST_CASE("hook events for a build of another project are refused") {
    auto [deps, gateways, db] = testDeps();
    const auto s = seedProject(deps);
    BuildEvent event;
    event.dedupeKey = "x";
    event.projectCode = "Mp";
    event.variantId = s.variant.id;
    event.commit = COMMIT_A;
    event.seq = 1;
    event.state = BuildState::Running;
    const auto r = ingestBuildEvent(deps, event);
    CHECK_FALSE(r.ok());
  }
}

TEST_SUITE("deploy use case") {
  TEST_CASE("checks the caller with Cc on every API call and records not_connected targets honestly") {
    auto [deps, gateways, db] = testDeps();
    const auto s = seedProject(deps);
    seedPlayableBuild(deps, s, COMMIT_A);
    const auto artifacts = deps.artifacts->listByProject("KD");
    const auto deployable = std::find_if(artifacts.begin(), artifacts.end(), [](const Artifact& a) { return a.delivery == ArtifactDelivery::Deployable; });
    REQUIRE(deployable != artifacts.end());
    const DeployCommand command{"KD", deployable->id, "staging", deployable->id, "staging"};

    const auto unavailable = deployArtifact(deps, command, std::string("token"));
    CHECK(errorCode(unavailable) == "identity_unavailable");

    gateways->identityResult = IdentityVerified{"u2", {"member"}};
    const auto member = deployArtifact(deps, command, std::string("token"));
    CHECK(errorCode(member) == "forbidden");
    CHECK(gateways->calls.deploy.empty());

    gateways->identityResult = IdentityVerified{"u1", {"director"}};
    const auto d = unwrap(deployArtifact(deps, command, std::string("token")));
    CHECK(d.state == DeploymentState::NotConnected);
    CHECK(gateways->calls.identityTokens.size() == 3);
  }
}
