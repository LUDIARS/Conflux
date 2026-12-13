#include "project-workspaces/domain/flow-observation.hpp"

namespace conflux::project_workspaces {

FlowObservation observeFlowFlag(const RegistryLookup& lookup, const std::string& now) {
  if (const auto* found = std::get_if<RegistryFound>(&lookup)) {
    if (!found->hasConfluxFlowField) {
      return FlowNotConnected{now, "Cc の project_codes に conflux_flow が未配備"};
    }
    if (found->confluxFlow.is_boolean() && found->confluxFlow.get<bool>()) return FlowEnabled{now};
    if (found->confluxFlow.is_boolean() && !found->confluxFlow.get<bool>()) return FlowDisabled{now};
    return FlowUnknown{now, "conflux_flow が boolean ではない"};
  }
  if (std::holds_alternative<RegistryMissing>(lookup)) {
    return FlowUnknown{now, "Cc にプロジェクトコードが見つからない"};
  }
  if (const auto* nc = std::get_if<RegistryNotConnected>(&lookup)) {
    return FlowNotConnected{now, nc->reason};
  }
  return FlowUnknown{now, std::get<RegistryUnknown>(lookup).reason};
}

}  // namespace conflux::project_workspaces
