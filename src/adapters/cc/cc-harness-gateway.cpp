#include "adapters/cc/cc-harness-gateway.hpp"

#include <utility>

#include "adapters/cc/status-mapping.hpp"

namespace conflux::adapters::cc {

HttpCcHarnessGateway::HttpCcHarnessGateway(std::shared_ptr<const CcHttpClient> client) : client_(std::move(client)) {}

ExternalOutcome<AcceptedTrue> HttpCcHarnessGateway::select(const std::string& sessionId, const flow_isolation::FlowSelection& selection) {
  Json sel = Json::object();
  sel["projectCode"] = selection.projectCode;
  sel["tide"] = selection.tide;
  sel["variant"] = selection.variant;
  sel["baseBranch"] = selection.baseBranch;
  sel["workBranch"] = selection.workBranch;
  Json body = Json::object();
  body["session_id"] = sessionId;
  body["selection"] = std::move(sel);
  const HttpOutcome result = client_->request("POST", std::string(HARNESS_SELECT_PATH), body);
  return commandOutcome<AcceptedTrue>(result, [](const std::optional<Json>&) { return std::optional<AcceptedTrue>(AcceptedTrue{}); });
}

}  // namespace conflux::adapters::cc
