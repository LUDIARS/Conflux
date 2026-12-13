#include "playable-results/domain/deploy-authorization.hpp"

#include <algorithm>
#include "augur/contract_runtime.hpp" /* augur-inject:import:7b980eeb */
#include "../../../contracts/authorize-deploy.contract.hpp" /* augur-inject:contract-predicate:d910c429 */

namespace conflux::playable_results {

namespace {

bool contains(const std::vector<std::string>& list, const std::string& value) {
  return std::find(list.begin(), list.end(), value) != list.end();
}

}  // namespace

Result<AuthorizedDeploy> authorizeDeploy(const DeployAuthorizationInput& input) { return ::augur::invoke_observed(::augur::ContractSpec{"C-13", "fc3a3bad", "src/playable-results/domain/deploy-authorization.cpp:15"}, contracts::authorize_deploy_checks, [&]() -> Result<AuthorizedDeploy> { /* augur-inject:contract-wrap:fc3a3bad */
  const auto& settings = input.settings;
  const auto& command = input.command;
  if (const auto* unavailable = std::get_if<IdentityUnavailable>(&input.identity)) {
    return fail("identity_unavailable", "Cc で本人/役職を確認できません: " + unavailable->reason);
  }
  if (const auto* unauthenticated = std::get_if<IdentityUnauthenticated>(&input.identity)) {
    return fail("unauthenticated", "本人確認に失敗しました: " + unauthenticated->reason);
  }
  const auto& identity = std::get<IdentityVerified>(input.identity);
  if (settings.managerRoles.empty()) {
    return fail("role_mapping_undecided", "管理職以上に該当する Cc 役職がプロジェクト設定で未定義です");
  }
  if (std::none_of(identity.roles.begin(), identity.roles.end(), [&](const std::string& r) { return contains(settings.managerRoles, r); })) {
    return fail("forbidden", "デプロイは管理職以上のみ実行できます");
  }
  if (!contains(settings.environments, command.environment)) {
    return fail("environment_not_configured", "デプロイ環境 " + command.environment + " はこのプロジェクトで設定されていません");
  }
  if (command.confirmArtifactId != command.artifactId || command.confirmEnvironment != command.environment) {
    return fail("confirmation_mismatch", "確認した成果物/環境と実行対象が一致しません");
  }
  const auto& artifact = input.artifact;
  if (!artifact || artifact->projectCode != command.projectCode) return fail("artifact_not_found", "成果物がこのプロジェクトにありません");
  if (artifact->delivery != ArtifactDelivery::Deployable) {
    return fail("artifact_not_deployable", "この成果物はデプロイ対象ではありません (DL 専用)");
  }
  const auto& build = input.build;
  if (!build || build->id != artifact->buildId || build->state != BuildState::Succeeded) {
    return fail("build_not_succeeded", "成功したビルドの成果物だけデプロイできます");
  }
  return AuthorizedDeploy{identity.actorId, identity.roles, *artifact, *build, command.environment};
}, input); /* augur-inject:contract-end:fc3a3bad */ }

Deployment newDeployment(const AuthorizedDeploy& auth, const DeployStamp& stamp) {
  Deployment d;
  d.id = stamp.id;
  d.projectCode = auth.artifact.projectCode;
  d.artifactId = auth.artifact.id;
  d.buildId = auth.build.id;
  d.variantId = auth.artifact.variantId;
  d.environment = auth.environment;
  d.actorId = auth.actorId;
  d.actorRoles = auth.actorRoles;
  d.state = DeploymentState::Requested;
  d.requestedAt = stamp.at;
  d.updatedAt = stamp.at;
  return d;
}

void to_json(Json& j, const IdentityVerification& v) {
  j = Json::object();
  if (const auto* verified = std::get_if<IdentityVerified>(&v)) {
    j["status"] = "verified";
    j["actorId"] = verified->actorId;
    j["roles"] = verified->roles;
  } else if (const auto* unauthenticated = std::get_if<IdentityUnauthenticated>(&v)) {
    j["status"] = "unauthenticated";
    j["reason"] = unauthenticated->reason;
  } else {
    j["status"] = "unavailable";
    j["reason"] = std::get<IdentityUnavailable>(v).reason;
  }
}

void to_json(Json& j, const AuthorizedDeploy& v) {
  j = Json::object();
  j["actorId"] = v.actorId;
  j["actorRoles"] = v.actorRoles;
  j["artifact"] = v.artifact;
  j["build"] = v.build;
  j["environment"] = v.environment;
}

}  // namespace conflux::playable_results
