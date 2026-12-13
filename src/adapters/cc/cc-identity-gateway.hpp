#pragma once
#include <memory>
#include <optional>
#include <string>

#include "adapters/cc/cc-http-client.hpp"
#include "playable-results/ports.hpp"

namespace conflux::adapters::cc {

/**
 * Asks Cc who the caller is and which roles they hold. The Cc route is not defined yet;
 * without it every check is `unavailable`, which denies role-gated actions.
 */
class HttpCcIdentityGateway : public playable_results::CcIdentityGateway {
 public:
  /** `identityPath` unset or empty: every check is `unavailable` and nothing is sent. */
  HttpCcIdentityGateway(std::shared_ptr<const CcHttpClient> client, std::optional<std::string> identityPath);

  playable_results::IdentityVerification verify(const std::optional<std::string>& actorToken) override;

 private:
  std::shared_ptr<const CcHttpClient> client_;
  std::optional<std::string> identityPath_;
};

}  // namespace conflux::adapters::cc
