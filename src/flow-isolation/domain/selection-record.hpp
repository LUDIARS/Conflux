#pragma once
#include <optional>
#include <string>

#include "flow-isolation/domain/selection.hpp"
#include "shared/external-outcome.hpp"
#include "shared/json.hpp"

namespace conflux::flow_isolation {

enum class SelectionState { Selected, Rejected, NotConnected, Unknown };

}  // namespace conflux::flow_isolation

CONFLUX_ENUM_STRINGS(conflux::flow_isolation::SelectionState,
                     {conflux::flow_isolation::SelectionState::Selected, "selected"},
                     {conflux::flow_isolation::SelectionState::Rejected, "rejected"},
                     {conflux::flow_isolation::SelectionState::NotConnected, "not_connected"},
                     {conflux::flow_isolation::SelectionState::Unknown, "unknown"})

namespace conflux::flow_isolation {

/** History of selections sent to the Cc harness, per Cc session. */
struct SelectionRecord {
  std::string id;
  std::string projectCode;
  std::string sessionId;
  std::string variantId;
  FlowSelection selection;
  SelectionState state = SelectionState::Unknown;
  std::optional<std::string> detail;
  std::string requestedAt;
  bool operator==(const SelectionRecord&) const = default;
};

struct SelectionOutcome {
  SelectionState state = SelectionState::Unknown;
  std::optional<std::string> detail;
};

template <class T>
SelectionOutcome selectionStateOf(const ExternalOutcome<T>& outcome) {
  if (std::holds_alternative<Accepted<T>>(outcome)) return {SelectionState::Selected, std::nullopt};
  if (const auto* r = std::get_if<Rejected>(&outcome)) {
    return {SelectionState::Rejected, std::to_string(r->status) + ": " + r->detail};
  }
  if (const auto* n = std::get_if<NotConnected>(&outcome)) return {SelectionState::NotConnected, n->reason};
  return {SelectionState::Unknown, std::get<UnknownOutcome>(outcome).reason};
}

std::string describeSelectionState(SelectionState state);

void to_json(Json& j, const SelectionRecord& v);
void from_json(const Json& j, SelectionRecord& v);

}  // namespace conflux::flow_isolation
