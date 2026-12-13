#include <doctest/doctest.h>

#include "playable-results/domain/deploy-authorization.hpp"

using namespace conflux;
using namespace conflux::playable_results;

namespace {

const std::string at = "2026-09-18T00:00:00.000Z";
const project_workspaces::DeploySettings settings{{"staging"}, {"manager"}};

Build succeededBuild() {
  Build b;
  b.id = "b1";
  b.projectCode = "KD";
  b.tideId = "t1";
  b.variantId = "v1";
  b.commit = "aaa1111";
  b.origin = BuildOrigin::HookReported;
  b.dedupeKey = "k";
  b.state = BuildState::Succeeded;
  b.eventSeq = 1;
  b.requestedAt = at;
  b.updatedAt = at;
  return b;
}

Artifact deployable() {
  Artifact a;
  a.id = "a1";
  a.projectCode = "KD";
  a.buildId = "b1";
  a.tideId = "t1";
  a.variantId = "v1";
  a.commit = "aaa1111";
  a.platform = "web";
  a.delivery = ArtifactDelivery::Deployable;
  a.uri = "https://x";
  a.createdAt = at;
  return a;
}

const DeployCommand command{"KD", "a1", "staging", "a1", "staging"};
const IdentityVerification manager = IdentityVerified{"u1", {"manager"}};

DeployAuthorizationInput input(project_workspaces::DeploySettings s, IdentityVerification identity, DeployCommand c, Artifact a, Build b) {
  return DeployAuthorizationInput{std::move(s), std::move(identity), std::move(c), std::move(a), std::move(b)};
}

}  // namespace

TEST_SUITE("deploy authorization") {
  TEST_CASE("denies below manager") {
    const auto r = authorizeDeploy(input(settings, IdentityVerified{"u2", {"member"}}, command, deployable(), succeededBuild()));
    REQUIRE_FALSE(r.ok());
    CHECK(r.error().code == "forbidden");
  }

  TEST_CASE("denies when Cc cannot verify the caller or the role mapping is undecided") {
    CHECK_FALSE(authorizeDeploy(input(settings, IdentityUnavailable{"x"}, command, deployable(), succeededBuild())).ok());
    const auto r = authorizeDeploy(input({settings.environments, {}}, manager, command, deployable(), succeededBuild()));
    REQUIRE_FALSE(r.ok());
    CHECK(r.error().code == "role_mapping_undecided");
  }

  TEST_CASE("requires the confirmed artifact/environment and a deployable artifact of a succeeded build") {
    DeployCommand otherConfirm = command;
    otherConfirm.confirmEnvironment = "prod";
    CHECK_FALSE(authorizeDeploy(input(settings, manager, otherConfirm, deployable(), succeededBuild())).ok());
    Artifact download = deployable();
    download.delivery = ArtifactDelivery::Download;
    CHECK_FALSE(authorizeDeploy(input(settings, manager, command, download, succeededBuild())).ok());
    Build failed = succeededBuild();
    failed.state = BuildState::Failed;
    CHECK_FALSE(authorizeDeploy(input(settings, manager, command, deployable(), failed)).ok());
    DeployCommand prod = command;
    prod.environment = "prod";
    prod.confirmEnvironment = "prod";
    CHECK_FALSE(authorizeDeploy(input(settings, manager, prod, deployable(), succeededBuild())).ok());
  }

  TEST_CASE("allows a manager and never turns unknown into success") {
    const auto r = authorizeDeploy(input(settings, manager, command, deployable(), succeededBuild()));
    REQUIRE(r.ok());
    const auto d = newDeployment(r.value(), {"d1", at});
    CHECK(applyDeployOutcome(d, ExternalOutcome<AcceptedTrue>{UnknownOutcome{"timeout"}}, at).state == DeploymentState::Unknown);
    CHECK(applyDeployOutcome(d, ExternalOutcome<AcceptedTrue>{NotConnected{"x"}}, at).state == DeploymentState::NotConnected);
  }
}
