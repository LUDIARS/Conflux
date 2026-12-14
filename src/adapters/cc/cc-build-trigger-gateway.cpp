#include "adapters/cc/cc-build-trigger-gateway.hpp"

#include <utility>

#include "adapters/cc/status-mapping.hpp"

namespace conflux::adapters::cc {

HttpCcBuildTriggerGateway::HttpCcBuildTriggerGateway(std::shared_ptr<const CcHttpClient> client, std::optional<std::string> buildPath)
    : client_(std::move(client)), buildPath_(std::move(buildPath)) {}

ExternalOutcome<AcceptedTrue> HttpCcBuildTriggerGateway::requestBuild(const playable_results::BuildRequestPayload& payload) {
  if (!buildPath_ || buildPath_->empty()) return NotConnected{"Cc のビルド要求経路が未定義 (CONFLUX_CC_BUILD_PATH 未設定)"};
  Json body = Json::object();
  body["dedupe_key"] = payload.dedupeKey;
  body["project_code"] = payload.ccProjectCode;
  body["tide"] = payload.tide;
  body["variant"] = payload.variant;
  body["commit"] = payload.commit;
  if (payload.branch && !payload.branch->empty()) body["branch"] = *payload.branch;
  body["platforms"] = payload.platforms;
  const HttpOutcome result = client_->request("POST", *buildPath_, body);
  return commandOutcome<AcceptedTrue>(result, [](const std::optional<Json>&) { return std::optional<AcceptedTrue>(AcceptedTrue{}); });
}

}  // namespace conflux::adapters::cc
