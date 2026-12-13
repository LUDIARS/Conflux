#pragma once
#include <memory>
#include <string>
#include <string_view>

#include "adapters/cc/cc-http-client.hpp"
#include "flow-isolation/ports.hpp"

namespace conflux::adapters::cc {

inline constexpr std::string_view HARNESS_SELECT_PATH = "/v1/harness/conflux/select";

/** Contract from Cc PR #1893: `{ session_id, selection: { projectCode, tide, variant, baseBranch, workBranch } }`. */
class HttpCcHarnessGateway : public flow_isolation::CcHarnessGateway {
 public:
  explicit HttpCcHarnessGateway(std::shared_ptr<const CcHttpClient> client);

  ExternalOutcome<AcceptedTrue> select(const std::string& sessionId, const flow_isolation::FlowSelection& selection) override;

 private:
  std::shared_ptr<const CcHttpClient> client_;
};

}  // namespace conflux::adapters::cc
