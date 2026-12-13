#include "adapters/cc/cc-project-registry.hpp"

#include <utility>

namespace conflux::adapters::cc {

namespace pw = project_workspaces;

namespace {

/**
 * `Array.isArray(body) ? body : body.project_codes ?? body.projects`, kept only when it is an array.
 * Returns nullptr for an unrecognised shape. (Non-object entries are dropped by the caller; they can
 * never carry `code`, so they could never match.)
 */
const Json* entriesOf(const std::optional<Json>& body) {
  if (!body) return nullptr;
  if (body->is_array()) return &*body;
  if (!body->is_object()) return nullptr;
  const Json* list = nullptr;
  auto codes = body->find("project_codes");
  if (codes != body->end() && !codes->is_null()) {
    list = &*codes;
  } else {
    auto projects = body->find("projects");
    if (projects != body->end()) list = &*projects;
  }
  return list && list->is_array() ? list : nullptr;
}

}  // namespace

HttpCcProjectRegistry::HttpCcProjectRegistry(std::shared_ptr<const CcHttpClient> client) : client_(std::move(client)) {}

pw::RegistryLookup HttpCcProjectRegistry::lookup(const std::string& ccProjectCode) {
  const HttpOutcome result = client_->request("GET", "/v1/project-codes");
  if (const auto* n = std::get_if<NotConnected>(&result)) return pw::RegistryNotConnected{n->reason};
  if (const auto* u = std::get_if<UnknownOutcome>(&result)) return pw::RegistryUnknown{u->reason};
  const auto& r = std::get<CcResponse>(result);
  if (r.status == 404) return pw::RegistryNotConnected{"Cc に /v1/project-codes がありません"};
  if (r.status >= 500) return pw::RegistryUnknown{"Cc エラー " + std::to_string(r.status)};
  if (r.status >= 400) return pw::RegistryUnknown{"Cc が照会を拒否 " + std::to_string(r.status)};
  const Json* entries = entriesOf(r.body);
  if (!entries) return pw::RegistryUnknown{"project-codes の応答形式を解釈できません"};
  for (const auto& entry : *entries) {
    if (!entry.is_object()) continue;
    auto code = entry.find("code");
    if (code == entry.end() || !code->is_string() || code->get_ref<const std::string&>() != ccProjectCode) continue;
    auto flow = entry.find("conflux_flow");
    if (flow == entry.end()) return pw::RegistryFound{false, Json(nullptr)};
    return pw::RegistryFound{true, *flow};
  }
  return pw::RegistryMissing{};
}

}  // namespace conflux::adapters::cc
