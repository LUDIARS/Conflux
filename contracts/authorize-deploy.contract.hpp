#pragma once
#include <algorithm>
#include <variant>

#include "augur/contract_runtime.hpp"
#include "contracts/contract-support.hpp"
#include "playable-results/domain/deploy-authorization.hpp"

/** C-13: only a Cc-verified manager-or-above on a configured environment is authorised. */
namespace contracts {
inline const auto authorize_deploy_checks = augur::post_only(
    [](const conflux::Result<conflux::playable_results::AuthorizedDeploy>& result,
       const conflux::playable_results::DeployAuthorizationInput& input) -> augur::Verdict {
      using conflux::playable_results::IdentityVerified;
      if (!result.ok()) return augur::pass();
      const auto* id = std::get_if<IdentityVerified>(&input.identity);
      if (id == nullptr) return augur::fail("unverified caller authorised");
      const auto& managers = input.settings.managerRoles;
      const bool manager = std::any_of(id->roles.begin(), id->roles.end(),
                                       [&](const auto& r) { return std::find(managers.begin(), managers.end(), r) != managers.end(); });
      if (!manager) return augur::fail("non-manager authorised");
      const auto& envs = input.settings.environments;
      return support::holds(std::find(envs.begin(), envs.end(), input.command.environment) != envs.end(),
                            "unconfigured environment authorised");
    });
}  // namespace contracts
