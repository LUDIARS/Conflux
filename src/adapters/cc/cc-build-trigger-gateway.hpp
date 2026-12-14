#pragma once
#include <memory>
#include <optional>
#include <string>

#include "adapters/cc/cc-http-client.hpp"
#include "playable-results/ports.hpp"

namespace conflux::adapters::cc {

/** Asks the Cc hook layer to build. The Cc route is not defined yet (remaining work). */
class HttpCcBuildTriggerGateway : public playable_results::BuildTriggerGateway {
 public:
  /** `buildPath` unset or empty: every request is `not_connected` and nothing is sent. */
  HttpCcBuildTriggerGateway(std::shared_ptr<const CcHttpClient> client, std::optional<std::string> buildPath);

  ExternalOutcome<AcceptedTrue> requestBuild(const playable_results::BuildRequestPayload& payload) override;

 private:
  std::shared_ptr<const CcHttpClient> client_;
  std::optional<std::string> buildPath_;
};

}  // namespace conflux::adapters::cc
