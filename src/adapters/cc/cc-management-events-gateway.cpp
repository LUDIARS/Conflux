#include "adapters/cc/cc-management-events-gateway.hpp"

#include <cstdint>
#include <utility>

#include "adapters/cc/status-mapping.hpp"
#include "shared/runtime.hpp"

namespace conflux::adapters::cc {

namespace mf = cc_management_feed;

HttpCcManagementEventsGateway::HttpCcManagementEventsGateway(std::shared_ptr<const CcHttpClient> client, std::optional<std::string> path)
    : client_(std::move(client)), path_(std::move(path)) {}

ExternalOutcome<mf::EventCreated> HttpCcManagementEventsGateway::send(const mf::ManagementSignal& signal) {
  if (!path_ || path_->empty()) return NotConnected{"Cc の変更受付経路が無効 (CONFLUX_CC_MANAGEMENT_EVENTS_PATH=off)"};
  Json body = Json::object();
  body["event_key"] = signal.eventKey;
  body["source"] = "cf";
  body["kind"] = signal.kind;
  body["project_code"] = signal.projectCode;
  body["target_key"] = signal.targetKey;
  body["origin"] = signal.origin;
  body["summary"] = signal.summary;
  // Date.parse(observedAt); an unparsable instant is NaN, which JSON.stringify writes as null.
  const long long observedAt = epochMsFromIso(signal.observedAt);
  body["observed_at"] = observedAt == -1 ? Json(nullptr) : Json(static_cast<std::int64_t>(observedAt));
  const HttpOutcome result = client_->request("POST", *path_, body);
  return commandOutcome<mf::EventCreated>(result, [](const std::optional<Json>& b) -> std::optional<mf::EventCreated> {
    if (!b || !b->is_object()) return std::nullopt;
    auto created = b->find("created");
    if (created == b->end() || !created->is_boolean()) return std::nullopt;
    return mf::EventCreated{created->get<bool>()};
  });
}

}  // namespace conflux::adapters::cc
