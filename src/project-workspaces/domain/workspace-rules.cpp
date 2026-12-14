#include "project-workspaces/domain/workspace-rules.hpp"

#include <algorithm>
#include <set>

#include "shared/js-number.hpp"
#include "shared/text.hpp"
#include "augur/contract_runtime.hpp" /* augur-inject:import:27d5767e */
#include "../../../contracts/plan-workspace.contract.hpp" /* augur-inject:contract-predicate:8a869a0c */

namespace conflux::project_workspaces {

using evolution_streams::BranchNamingPolicy;
using evolution_streams::MainlineNaming;

namespace {

/** /^[A-Za-z][A-Za-z0-9]{0,15}$/ */
bool matchesProjectCode(const std::string& s) {
  auto alpha = [](char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'); };
  if (s.empty() || s.size() > 16 || !alpha(s[0])) return false;
  for (std::size_t i = 1; i < s.size(); ++i) {
    if (!alpha(s[i]) && !(s[i] >= '0' && s[i] <= '9')) return false;
  }
  return true;
}

/*
 * Settled by neco on 2026-09-20; until then every one of these was refused rather than guessed.
 * A project may still override each of them, and an invalid value is still refused.
 *
 * - Naming: `evolution/<tide>/<variant>/main`. Git cannot hold both `evolution/x/y` and anything
 *   beneath it, so letting the variant itself be the mainline would close that namespace for good.
 * - Rating: one axis, how much fun it was, alongside the free-text comment. CF-UX-1 asks for short
 *   and asynchronous opinions to survive, and every extra axis is a reason not to post one.
 * - Build: on a recorded change to the variant's mainline, for web, so a reader can play the
 *   difference without downloading anything (CF-UX-2). Cf keeps no artifact, only the reported URI.
 * - Deploy: one environment to try things in. `managerRoles` stays empty, which denies deploying,
 *   because Cc has no role vocabulary yet to check anyone against (CF-DEPLOY-001).
 */
BranchNamingPolicy settledBranchNaming() { return BranchNamingPolicy{"evolution", "feature", MainlineNaming::SuffixMain}; }
RatingScale settledRatingScale() { return RatingScale{1, 5, {RatingItem{"fun", "面白さ"}}}; }
BuildSettings settledBuild() { return BuildSettings{{BuildTrigger::VariantMainlineUpdated}, {"web"}}; }
std::vector<std::string> settledDeployEnvironments() { return {"試遊"}; }

/** Address keys each destination kind must carry so Cc can resolve it. */
std::optional<std::vector<std::string>> requiredAddressKeys(SpawnDestinationKind kind) {
  switch (kind) {
    case SpawnDestinationKind::Subsidiary: return std::vector<std::string>{"subsidiaryId"};
    case SpawnDestinationKind::Discord: return std::vector<std::string>{"guildId", "channelId"};
    case SpawnDestinationKind::Slack: return std::vector<std::string>{"workspaceId", "channelId"};
    default: return std::nullopt;
  }
}

bool unique(const std::vector<std::string>& values) {
  return std::set<std::string>(values.begin(), values.end()).size() == values.size();
}

Result<Unit> validateDestinations(const std::vector<SpawnDestination>& destinations) {
  std::vector<std::string> ids;
  for (const auto& d : destinations) ids.push_back(d.id);
  if (!unique(ids)) return fail("invalid_destination", "spawn 先の id が重複しています");
  for (const auto& d : destinations) {
    const auto required = requiredAddressKeys(d.kind);
    if (!required) return fail("invalid_destination", "spawn 先 " + d.id + " の種別が不明です");
    if (jsTrim(d.label).empty()) return fail("invalid_destination", "spawn 先 " + d.id + " の表示名が空です");
    for (const auto& key : *required) {
      const std::string* value = d.address.get(key);
      if (value == nullptr || jsTrim(*value).empty()) {
        return fail("invalid_destination", "spawn 先 " + d.id + " に " + key + " が必要です");
      }
    }
  }
  return Unit{};
}

Result<Unit> validateRatingScale(const RatingScale& scale) {
  if (!jsIsInteger(scale.min) || !jsIsInteger(scale.max) || scale.min >= scale.max) {
    return fail("invalid_rating_scale", "評価尺度は整数で min < max にしてください");
  }
  if (scale.items.empty()) return fail("invalid_rating_scale", "評価項目を 1 つ以上指定してください");
  std::vector<std::string> keys;
  for (const auto& i : scale.items) keys.push_back(i.key);
  if (!unique(keys)) return fail("invalid_rating_scale", "評価項目のキーが重複しています");
  return Unit{};
}

Result<Unit> validateBuild(const BuildSettings& build) {
  if (std::any_of(build.triggers.begin(), build.triggers.end(), [](BuildTrigger t) {
        return t != BuildTrigger::VariantMainlineUpdated && t != BuildTrigger::WorkBranchSubmitted;
      })) {
    return fail("invalid_build_settings", "ビルド契機の指定が不明です");
  }
  if (!unique(build.platforms)) return fail("invalid_build_settings", "対応平台が重複しています");
  return Unit{};
}

Result<Unit> validateDeploy(const DeploySettings& deploy) {
  if (!unique(deploy.environments) ||
      std::any_of(deploy.environments.begin(), deploy.environments.end(), [](const std::string& e) { return jsTrim(e).empty(); })) {
    return fail("invalid_deploy_settings", "デプロイ環境名が空か重複しています");
  }
  if (std::any_of(deploy.managerRoles.begin(), deploy.managerRoles.end(), [](const std::string& r) { return jsTrim(r).empty(); })) {
    return fail("invalid_deploy_settings", "管理職ロール名が空です");
  }
  return Unit{};
}

}  // namespace

Result<ProjectWorkspace> planWorkspace(const std::optional<ProjectWorkspace>& existing, const WorkspaceSettingsInput& input,
                                       const std::string& now) { return ::augur::invoke_observed(::augur::ContractSpec{"C-9", "58430c3d", "src/project-workspaces/domain/workspace-rules.cpp:110"}, contracts::plan_workspace_checks, [&]() -> Result<ProjectWorkspace> { /* augur-inject:contract-wrap:58430c3d */
  if (!matchesProjectCode(input.projectCode) || !matchesProjectCode(input.ccProjectCode)) {
    return fail("invalid_project_code", "プロジェクトコードは英字で始まる英数字 16 文字以内で指定してください");
  }
  if (jsTrim(input.name).empty()) return fail("missing_field", "プロジェクト名を入力してください");
  if (input.branchNaming) {
    auto naming = evolution_streams::validateBranchNamingPolicy(*input.branchNaming);
    if (!naming) return naming.failure();
  }
  if (auto r = validateDestinations(input.spawnDestinations); !r) return r.failure();
  if (input.ratingScale) {
    if (auto r = validateRatingScale(*input.ratingScale); !r) return r.failure();
  }
  if (auto r = validateBuild(input.build); !r) return r.failure();
  if (auto r = validateDeploy(input.deploy); !r) return r.failure();

  // An empty build or deploy list is what a caller sends when it has nothing to say about them,
  // so the settled answer fills it in; a list with entries is the project's own choice and stands.
  BuildSettings build{
      !input.build.triggers.empty() ? input.build.triggers : settledBuild().triggers,
      !input.build.platforms.empty() ? input.build.platforms : settledBuild().platforms,
  };
  DeploySettings deploy{
      !input.deploy.environments.empty() ? input.deploy.environments : settledDeployEnvironments(),
      input.deploy.managerRoles,
  };

  ProjectWorkspace ws;
  ws.id = input.projectCode;
  ws.projectCode = input.projectCode;
  ws.name = jsTrim(input.name);
  ws.ccProjectCode = input.ccProjectCode;
  ws.branchNaming = input.branchNaming ? *input.branchNaming : settledBranchNaming();
  ws.spawnDestinations = input.spawnDestinations;
  ws.ratingScale = input.ratingScale ? *input.ratingScale : settledRatingScale();
  ws.build = std::move(build);
  ws.deploy = std::move(deploy);
  ws.debugIntake = input.debugIntake;
  if (existing && existing->autonomousAdoption) ws.autonomousAdoption = existing->autonomousAdoption;
  // Observation belongs to Cc; configuring Cf never flips it.
  ws.flowObservation = existing ? existing->flowObservation : FlowObservation{FlowUnknown{std::nullopt, "Cc 未照会"}};
  ws.createdAt = existing ? existing->createdAt : now;
  ws.updatedAt = now;
  return ws;
}, existing, input, now); /* augur-inject:contract-end:58430c3d */ }

Result<BranchNamingPolicy> requireBranchNaming(const ProjectWorkspace& ws) {
  if (ws.branchNaming) return *ws.branchNaming;
  return fail("branch_naming_undecided",
              "本流ブランチの物理命名が未設定です (プロジェクト設定を保存し直すと既定の evolution/x/y/main が入ります)");
}

bool isFlowEnabled(const FlowObservation& observation) { return std::holds_alternative<FlowEnabled>(observation); }

std::string describeFlowObservation(const FlowObservation& observation) {
  if (std::holds_alternative<FlowEnabled>(observation)) return "Cf Flow 有効 (Cc 報告)";
  if (std::holds_alternative<FlowDisabled>(observation)) return "Cf Flow 無効 (Cc 報告)";
  if (const auto* n = std::get_if<FlowNotConnected>(&observation)) return "Cf Flow 未接続: " + n->reason;
  return "Cf Flow 状態不明: " + std::get<FlowUnknown>(observation).reason;
}

bool canIngestDebugFeedback(const ProjectWorkspace& ws) { return ws.debugIntake && isFlowEnabled(ws.flowObservation); }

std::optional<SpawnDestination> findDestination(const ProjectWorkspace& ws, const std::string& destinationId) {
  for (const auto& d : ws.spawnDestinations) {
    if (d.id == destinationId) return d;
  }
  return std::nullopt;
}

}  // namespace conflux::project_workspaces
