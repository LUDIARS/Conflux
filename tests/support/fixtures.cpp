#include "support/fixtures.hpp"

#include <atomic>

namespace conflux::testing {

namespace {

class SteppingClock final : public Clock {
 public:
  explicit SteppingClock(long long start) : t_(start) {}
  std::string now() override { return isoFromEpochMs(t_.fetch_add(1000)); }

 private:
  std::atomic<long long> t_;
};

class SequentialIds final : public IdGenerator {
 public:
  std::string next(const std::string& prefix) override { return prefix + "_" + std::to_string(++n_); }

 private:
  std::atomic<long long> n_{0};
};

class FakeRegistry final : public project_workspaces::CcProjectRegistry {
 public:
  explicit FakeRegistry(std::shared_ptr<FakeGateways> g) : g_(std::move(g)) {}
  project_workspaces::RegistryLookup lookup(const std::string&) override {
    auto lock = g_->lock();
    return g_->registryResult;
  }

 private:
  std::shared_ptr<FakeGateways> g_;
};

class FakeHarness final : public flow_isolation::CcHarnessGateway {
 public:
  explicit FakeHarness(std::shared_ptr<FakeGateways> g) : g_(std::move(g)) {}
  ExternalOutcome<AcceptedTrue> select(const std::string& sessionId, const flow_isolation::FlowSelection& selection) override {
    auto lock = g_->lock();
    g_->calls.select.push_back({sessionId, selection});
    return g_->harnessOutcome;
  }

 private:
  std::shared_ptr<FakeGateways> g_;
};

class FakeSpawner final : public implementation_requests::CcSpawnGateway {
 public:
  explicit FakeSpawner(std::shared_ptr<FakeGateways> g) : g_(std::move(g)) {}
  ExternalOutcome<implementation_requests::SpawnAccepted> spawn(const implementation_requests::SpawnPayload& payload) override {
    auto lock = g_->lock();
    g_->calls.spawn.push_back(payload);
    return g_->spawnOutcome;
  }
  implementation_requests::SpawnLookup lookup(const std::string& key) override {
    auto lock = g_->lock();
    g_->calls.lookup.push_back(key);
    return g_->spawnLookup;
  }

 private:
  std::shared_ptr<FakeGateways> g_;
};

class FakeBuildTrigger final : public playable_results::BuildTriggerGateway {
 public:
  explicit FakeBuildTrigger(std::shared_ptr<FakeGateways> g) : g_(std::move(g)) {}
  ExternalOutcome<AcceptedTrue> requestBuild(const playable_results::BuildRequestPayload& payload) override {
    auto lock = g_->lock();
    g_->calls.build.push_back(payload);
    return g_->buildOutcome;
  }

 private:
  std::shared_ptr<FakeGateways> g_;
};

class FakeIdentity final : public playable_results::CcIdentityGateway {
 public:
  explicit FakeIdentity(std::shared_ptr<FakeGateways> g) : g_(std::move(g)) {}
  playable_results::IdentityVerification verify(const std::optional<std::string>& token) override {
    auto lock = g_->lock();
    g_->calls.identityTokens.push_back(token);
    return g_->identityResult;
  }

 private:
  std::shared_ptr<FakeGateways> g_;
};

class FakeDeployTarget final : public playable_results::DeployGateway {
 public:
  explicit FakeDeployTarget(std::shared_ptr<FakeGateways> g) : g_(std::move(g)) {}
  ExternalOutcome<AcceptedTrue> deploy(const playable_results::DeployPayload& payload) override {
    auto lock = g_->lock();
    g_->calls.deploy.push_back(payload);
    return g_->deployOutcome;
  }

 private:
  std::shared_ptr<FakeGateways> g_;
};

class FakeManagementEvents final : public cc_management_feed::CcManagementEventsGateway {
 public:
  explicit FakeManagementEvents(std::shared_ptr<FakeGateways> g) : g_(std::move(g)) {}
  ExternalOutcome<cc_management_feed::EventCreated> send(const cc_management_feed::ManagementSignal& signal) override {
    auto lock = g_->lock();
    g_->calls.management.push_back(signal);
    return g_->managementOutcome;
  }

 private:
  std::shared_ptr<FakeGateways> g_;
};

}  // namespace

std::shared_ptr<Clock> steppingClock(long long startMs) { return std::make_shared<SteppingClock>(startMs); }

std::shared_ptr<IdGenerator> sequentialIds() { return std::make_shared<SequentialIds>(); }

std::shared_ptr<FakeGateways> fakeGateways() { return std::make_shared<FakeGateways>(); }

adapters::Gateways gatewaysOf(const std::shared_ptr<FakeGateways>& fake) {
  adapters::Gateways g;
  g.registry = std::make_shared<FakeRegistry>(fake);
  g.harness = std::make_shared<FakeHarness>(fake);
  g.spawner = std::make_shared<FakeSpawner>(fake);
  g.buildTrigger = std::make_shared<FakeBuildTrigger>(fake);
  g.identity = std::make_shared<FakeIdentity>(fake);
  g.deployTarget = std::make_shared<FakeDeployTarget>(fake);
  g.managementEvents = std::make_shared<FakeManagementEvents>(fake);
  return g;
}

TestDeps testDeps() {
  auto db = std::make_shared<adapters::MemoryDatabase>();
  auto gateways = fakeGateways();
  auto deps = adapters::composeDeps(db, gatewaysOf(gateways),
                                    adapters::Runtime{steppingClock(), sequentialIds(), HOOK_TOKEN, adapters::config::ConfluxMode::Org});
  return TestDeps{std::move(deps), std::move(gateways), std::move(db)};
}

project_workspaces::WorkspaceSettingsInput workspaceInput() {
  using namespace project_workspaces;
  WorkspaceSettingsInput input;
  input.projectCode = "KD";
  input.name = "KonbiniDominant";
  input.ccProjectCode = "KD";
  input.branchNaming = evolution_streams::BranchNamingPolicy{"evolution", "feature", evolution_streams::MainlineNaming::SuffixMain};
  input.spawnDestinations = {SpawnDestination{"discord-kd", SpawnDestinationKind::Discord, "KD Discord", {{"guildId", "g1"}, {"channelId", "c1"}}}};
  input.ratingScale = RatingScale{1, 5, {{"fun", "面白さ"}, {"fit", "コンセプト適合"}}};
  input.build = BuildSettings{{BuildTrigger::VariantMainlineUpdated}, {"windows"}};
  input.deploy = DeploySettings{{"staging"}, {"manager", "director"}};
  input.debugIntake = true;
  return input;
}

}  // namespace conflux::testing
