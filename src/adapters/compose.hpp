#pragma once
#include <memory>
#include <optional>
#include <string>

#include "adapters/config/load-config.hpp"
#include "adapters/http/app-deps.hpp"
#include "shared/record-store.hpp"
#include "shared/runtime.hpp"

namespace conflux::adapters {

struct Gateways {
  std::shared_ptr<project_workspaces::CcProjectRegistry> registry;
  std::shared_ptr<flow_isolation::CcHarnessGateway> harness;
  std::shared_ptr<implementation_requests::CcSpawnGateway> spawner;
  std::shared_ptr<playable_results::BuildTriggerGateway> buildTrigger;
  std::shared_ptr<playable_results::CcIdentityGateway> identity;
  std::shared_ptr<playable_results::DeployGateway> deployTarget;
  std::shared_ptr<cc_management_feed::CcManagementEventsGateway> managementEvents;
};

/** `{ clock, ids, hookToken, mode }`. */
struct Runtime {
  std::shared_ptr<Clock> clock;
  std::shared_ptr<IdGenerator> ids;
  std::optional<std::string> hookToken;
  config::ConfluxMode mode = config::ConfluxMode::Org;
};

/** Wires stores and gateways into the dependency set every use case receives. */
http::AppDeps composeDeps(const std::shared_ptr<Database>& db, const Gateways& gateways, const Runtime& runtime);

}  // namespace conflux::adapters
