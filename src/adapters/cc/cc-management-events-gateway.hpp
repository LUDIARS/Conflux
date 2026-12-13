#pragma once
#include <memory>
#include <optional>
#include <string>

#include "adapters/cc/cc-http-client.hpp"
#include "cc-management-feed/ports.hpp"

namespace conflux::adapters::cc {

/** Posts one Cf change to the Cc CDGD management feed (Cc PR #2218, deployed). */
class HttpCcManagementEventsGateway : public cc_management_feed::CcManagementEventsGateway {
 public:
  /** `path` unset or empty (CONFLUX_CC_MANAGEMENT_EVENTS_PATH=off): every send is `not_connected` and nothing is sent. */
  HttpCcManagementEventsGateway(std::shared_ptr<const CcHttpClient> client, std::optional<std::string> path);

  ExternalOutcome<cc_management_feed::EventCreated> send(const cc_management_feed::ManagementSignal& signal) override;

 private:
  std::shared_ptr<const CcHttpClient> client_;
  std::optional<std::string> path_;
};

}  // namespace conflux::adapters::cc
