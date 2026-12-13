#include "adapters/deploy/unconfigured-deploy-gateway.hpp"

namespace conflux::adapters {

ExternalOutcome<AcceptedTrue> UnconfiguredDeployGateway::deploy(const playable_results::DeployPayload& payload) {
  return NotConnected{"デプロイ先 " + payload.environment + " の実行手段が未確定のため未実行"};
}

}  // namespace conflux::adapters
