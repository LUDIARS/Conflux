#pragma once
#include "playable-results/ports.hpp"

namespace conflux::adapters {

/**
 * Deploy targets and the execution mechanism are undecided (CF-DEPLOY-001). This gateway
 * is the only implementation until they are: it reports `not_connected` for every call,
 * so an authorised deploy is recorded honestly as "not executed".
 */
class UnconfiguredDeployGateway : public playable_results::DeployGateway {
 public:
  ExternalOutcome<AcceptedTrue> deploy(const playable_results::DeployPayload& payload) override;
};

}  // namespace conflux::adapters
