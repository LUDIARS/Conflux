#include "adapters/cc/cc-spawn-gateway.hpp"

#include <utility>

#include "adapters/cc/status-mapping.hpp"
#include "adapters/js-semantics.hpp"

namespace conflux::adapters::cc {

namespace ir = implementation_requests;

namespace {

/** `session_id` must be a non-empty string; `run_id` is kept only when it is a string. */
std::optional<ir::SpawnAccepted> acceptSpawn(const std::optional<Json>& body) {
  if (!body || !body->is_object()) return std::nullopt;
  auto sid = body->find("session_id");
  if (sid == body->end() || !sid->is_string() || sid->get_ref<const std::string&>().empty()) return std::nullopt;
  ir::SpawnAccepted out{sid->get<std::string>(), std::nullopt};
  auto rid = body->find("run_id");
  if (rid != body->end() && rid->is_string()) out.runId = rid->get<std::string>();
  return out;
}

bool configured(const std::optional<std::string>& path) { return path && !path->empty(); }

}  // namespace

HttpCcSpawnGateway::HttpCcSpawnGateway(std::shared_ptr<const CcHttpClient> client, SpawnRoutes routes)
    : client_(std::move(client)), routes_(std::move(routes)) {}

ExternalOutcome<ir::SpawnAccepted> HttpCcSpawnGateway::spawn(const ir::SpawnPayload& payload) {
  if (!configured(routes_.spawnPath)) return NotConnected{"Cc の Cf spawn 経路が未定義 (CONFLUX_CC_SPAWN_PATH 未設定)"};
  Json body = Json::object();
  body["idempotency_key"] = payload.idempotencyKey;
  body["project_code"] = payload.ccProjectCode;
  body["destination"] = payload.destination;
  body["selection"] = payload.selection;
  body["title"] = payload.title;
  body["brief"] = payload.brief;
  body["requested_by"] = payload.requestedBy;
  body["source_comments"] = payload.sourceComments;
  const HttpOutcome result = client_->request("POST", *routes_.spawnPath, body);
  return commandOutcome<ir::SpawnAccepted>(result, acceptSpawn);
}

ir::SpawnLookup HttpCcSpawnGateway::lookup(const std::string& idempotencyKey) {
  if (!configured(routes_.lookupPath)) return ir::SpawnUnavailable{"Cc の spawn 照会経路が未定義 (CONFLUX_CC_SPAWN_LOOKUP_PATH 未設定)"};
  const HttpOutcome result = client_->request("GET", *routes_.lookupPath + "?idempotency_key=" + encodeURIComponent(idempotencyKey));
  if (const auto* n = std::get_if<NotConnected>(&result)) return ir::SpawnUnavailable{n->reason};
  if (const auto* u = std::get_if<UnknownOutcome>(&result)) return ir::SpawnUnavailable{u->reason};
  const auto& r = std::get<CcResponse>(result);
  if (r.status == 404) return ir::SpawnAbsent{};
  if (r.status < 200 || r.status >= 300) return ir::SpawnUnavailable{"Cc エラー " + std::to_string(r.status)};
  auto found = acceptSpawn(r.body);
  if (!found) return ir::SpawnUnavailable{"照会応答に session_id がありません"};
  return ir::SpawnFound{std::move(found->sessionId), std::move(found->runId)};
}

}  // namespace conflux::adapters::cc
