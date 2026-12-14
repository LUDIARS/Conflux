#pragma once
#include "augur/contract_runtime.hpp"
#include "contracts/contract-support.hpp"
#include "implementation-requests/domain/request-rules.hpp"

/** C-10: a request that may have reached Cc is never sent again without reconciliation. */
namespace contracts {
inline const auto next_spawn_action_checks = augur::post_only(
    [](const conflux::implementation_requests::SpawnAction& action,
       const conflux::implementation_requests::ImplementationRequest& request) -> augur::Verdict {
      using namespace conflux::implementation_requests;
      const bool uncertain = request.state == RequestState::Requested || request.state == RequestState::Unknown;
      return support::holds(!uncertain || action != SpawnAction::Send, "uncertain request resent");
    });
}  // namespace contracts
