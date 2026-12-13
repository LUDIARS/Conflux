#pragma once
#include <memory>
#include <optional>
#include <string>

#include "adapters/cc/cc-http-client.hpp"
#include "implementation-requests/ports.hpp"

namespace conflux::adapters::cc {

struct SpawnRoutes {
  /** Cc route that spawns a session for Cf. Unset (or empty) until Cc defines it (remaining work). */
  std::optional<std::string> spawnPath;
  /** Cc route that looks a spawn up by idempotency key. */
  std::optional<std::string> lookupPath;
};

/**
 * Spawn adapter. While Cc has no Cf spawn route configured it reports `not_connected`
 * (nothing sent) rather than pretending a session started.
 */
class HttpCcSpawnGateway : public implementation_requests::CcSpawnGateway {
 public:
  HttpCcSpawnGateway(std::shared_ptr<const CcHttpClient> client, SpawnRoutes routes);

  ExternalOutcome<implementation_requests::SpawnAccepted> spawn(const implementation_requests::SpawnPayload& payload) override;
  implementation_requests::SpawnLookup lookup(const std::string& idempotencyKey) override;

 private:
  std::shared_ptr<const CcHttpClient> client_;
  SpawnRoutes routes_;
};

}  // namespace conflux::adapters::cc
