#include "adapters/cc/cc-identity-gateway.hpp"

#include <utility>
#include <vector>

namespace conflux::adapters::cc {

namespace pr = playable_results;

HttpCcIdentityGateway::HttpCcIdentityGateway(std::shared_ptr<const CcHttpClient> client, std::optional<std::string> identityPath)
    : client_(std::move(client)), identityPath_(std::move(identityPath)) {}

pr::IdentityVerification HttpCcIdentityGateway::verify(const std::optional<std::string>& actorToken) {
  if (!identityPath_ || identityPath_->empty()) return pr::IdentityUnavailable{"Cc の役職照会経路が未定義 (CONFLUX_CC_IDENTITY_PATH 未設定)"};
  if (!actorToken || actorToken->empty()) return pr::IdentityUnauthenticated{"本人確認トークンがありません"};
  const HttpOutcome result = client_->request("GET", *identityPath_, std::nullopt, {{"authorization", "Bearer " + *actorToken}});
  if (const auto* n = std::get_if<NotConnected>(&result)) return pr::IdentityUnavailable{n->reason};
  if (const auto* u = std::get_if<UnknownOutcome>(&result)) return pr::IdentityUnavailable{u->reason};
  const auto& r = std::get<CcResponse>(result);
  if (r.status == 401 || r.status == 403) return pr::IdentityUnauthenticated{"Cc が本人確認を拒否 (" + std::to_string(r.status) + ")"};
  if (r.status < 200 || r.status >= 300) return pr::IdentityUnavailable{"Cc エラー " + std::to_string(r.status)};
  const pr::IdentityUnavailable malformed{"役職照会の応答形式を解釈できません"};
  // Only an object can carry `actor_id` (a string body has no such property).
  if (!r.body || !r.body->is_object()) return malformed;
  auto actor = r.body->find("actor_id");
  auto roles = r.body->find("roles");
  if (actor == r.body->end() || !actor->is_string() || roles == r.body->end() || !roles->is_array()) return malformed;
  std::vector<std::string> out;
  out.reserve(roles->size());
  for (const auto& role : *roles) {
    if (!role.is_string()) return malformed;
    out.push_back(role.get<std::string>());
  }
  return pr::IdentityVerified{actor->get<std::string>(), std::move(out)};
}

}  // namespace conflux::adapters::cc
