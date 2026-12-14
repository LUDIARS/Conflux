#pragma once
/** Port of tests/support/fixtures.ts: deterministic runtime, programmable gateways, settings. */
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "adapters/compose.hpp"
#include "adapters/http/app-deps.hpp"
#include "adapters/storage/memory-database.hpp"
#include "cc-management-feed/domain/model.hpp"
#include "cc-management-feed/ports.hpp"
#include "flow-isolation/domain/selection.hpp"
#include "implementation-requests/domain/model.hpp"
#include "implementation-requests/ports.hpp"
#include "playable-results/domain/deploy-authorization.hpp"
#include "playable-results/ports.hpp"
#include "project-workspaces/domain/flow-observation.hpp"
#include "project-workspaces/domain/workspace-rules.hpp"
#include "shared/external-outcome.hpp"
#include "shared/runtime.hpp"

namespace conflux::testing {

using adapters::http::AppDeps;

/** Clock advancing one second per call from 2026-09-18T00:00:00.000Z (or `startMs`). Thread safe. */
std::shared_ptr<Clock> steppingClock(long long startMs = 1789689600000LL);

/** `${prefix}_${++n}`. Thread safe. */
std::shared_ptr<IdGenerator> sequentialIds();

struct SelectCall {
  std::string sessionId;
  flow_isolation::FlowSelection selection;
};

/**
 * Programmable fakes; every call is recorded so tests can assert what was (not) sent. Set the
 * outcome members before driving a use case; read `calls` afterwards (`lock()` when other threads
 * may still be calling).
 */
struct FakeGateways {
  project_workspaces::RegistryLookup registryResult = project_workspaces::RegistryNotConnected{"test"};
  ExternalOutcome<AcceptedTrue> harnessOutcome = NotConnected{"harness endpoint absent"};
  ExternalOutcome<implementation_requests::SpawnAccepted> spawnOutcome = NotConnected{"spawn route absent"};
  implementation_requests::SpawnLookup spawnLookup = implementation_requests::SpawnUnavailable{"lookup route absent"};
  ExternalOutcome<AcceptedTrue> buildOutcome = NotConnected{"build route absent"};
  playable_results::IdentityVerification identityResult = playable_results::IdentityUnavailable{"identity route absent"};
  ExternalOutcome<AcceptedTrue> deployOutcome = NotConnected{"deploy target undecided"};
  ExternalOutcome<cc_management_feed::EventCreated> managementOutcome = Accepted<cc_management_feed::EventCreated>{{true}};

  struct Calls {
    std::vector<SelectCall> select;
    std::vector<implementation_requests::SpawnPayload> spawn;
    std::vector<std::string> lookup;
    std::vector<playable_results::BuildRequestPayload> build;
    std::vector<playable_results::DeployPayload> deploy;
    std::vector<std::optional<std::string>> identityTokens;
    std::vector<cc_management_feed::ManagementSignal> management;
  } calls;

  std::mutex mu;
  std::unique_lock<std::mutex> lock() { return std::unique_lock<std::mutex>(mu); }
};

std::shared_ptr<FakeGateways> fakeGateways();

/** The gateway interfaces backed by one FakeGateways. */
adapters::Gateways gatewaysOf(const std::shared_ptr<FakeGateways>& fake);

inline const std::string HOOK_TOKEN = "test-hook-token-0123456789abcdef0123";

struct TestDeps {
  AppDeps deps;
  std::shared_ptr<FakeGateways> gateways;
  std::shared_ptr<adapters::MemoryDatabase> db;
};

TestDeps testDeps();

/**
 * KD settings. TS `workspaceInput(overrides)` spreads a partial; in C++ take the default and
 * assign the members to override.
 */
project_workspaces::WorkspaceSettingsInput workspaceInput();

inline const std::string COMMIT_A = "aaaaaaa1111111";
inline const std::string COMMIT_B = "bbbbbbb2222222";

}  // namespace conflux::testing
