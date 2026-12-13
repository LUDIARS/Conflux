#pragma once
#include <string>
#include <variant>

#include "project-workspaces/domain/model.hpp"
#include "shared/json.hpp"

namespace conflux::project_workspaces {

/** What the Cc project registry returned for one project code. `kind`: 'found'. */
struct RegistryFound {
  bool hasConfluxFlowField = false;
  /** The raw `conflux_flow` value (`unknown` in TS); null when the field is absent. */
  Json confluxFlow;
};
/** `kind: 'missing'`. */
struct RegistryMissing {};
/** `kind: 'not_connected'`. */
struct RegistryNotConnected {
  std::string reason;
};
/** `kind: 'unknown'`. */
struct RegistryUnknown {
  std::string reason;
};
using RegistryLookup = std::variant<RegistryFound, RegistryMissing, RegistryNotConnected, RegistryUnknown>;

/**
 * Interprets Cc's `project_codes.conflux_flow`. Only a literal `true` means enabled.
 * A registry without the field is a Cc that has not deployed the Cf setting yet (PR #1893),
 * which is "not connected" rather than "disabled".
 */
FlowObservation observeFlowFlag(const RegistryLookup& lookup, const std::string& now);

}  // namespace conflux::project_workspaces
