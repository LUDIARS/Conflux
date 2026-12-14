#include "flow-isolation/application/selection-use-cases.hpp"

#include "evolution-streams/application/flow-use-cases.hpp"
#include "project-workspaces/application/workspace-use-cases.hpp"
#include "project-workspaces/domain/workspace-rules.hpp"
#include "shared/text.hpp"

namespace conflux::flow_isolation {

using evolution_streams::requireTide;
using evolution_streams::requireVariant;
using project_workspaces::requireWorkspace;

Result<FlowSelection> resolveSelection(const SelectionLookupDeps& deps, const SelectionTarget& target) {
  auto ws = requireWorkspace(deps.workspaces, target.projectCode);
  if (!ws) return ws.failure();
  auto naming = project_workspaces::requireBranchNaming(ws.value());
  if (!naming) return naming.failure();
  auto variant = requireVariant(deps.variants, target.projectCode, target.variantId);
  if (!variant) return variant.failure();
  auto tide = requireTide(deps.tides, target.projectCode, variant.value().tideId);
  if (!tide) return tide.failure();
  return buildFlowSelection(naming.value(), FlowSelectionInput{ws.value().ccProjectCode, tide.value().slug, variant.value().slug, target.task});
}

Result<SelectionRecord> selectFlowForSession(const SelectionDeps& deps, const SessionSelectionInput& input) {
  if (jsTrim(input.sessionId).empty()) return fail("missing_session", "Cc セッション id が必要です");
  auto selection = resolveSelection(deps, input);
  if (!selection) return selection.failure();
  const auto outcome = deps.harness->select(input.sessionId, selection.value());
  const auto state = selectionStateOf(outcome);
  SelectionRecord record;
  record.id = deps.ids->next("selection");
  record.projectCode = input.projectCode;
  record.sessionId = input.sessionId;
  record.variantId = input.variantId;
  record.selection = selection.value();
  record.state = state.state;
  if (state.detail && !state.detail->empty()) record.detail = state.detail;
  record.requestedAt = deps.clock->now();
  deps.selections->put(record);
  return record;
}

}  // namespace conflux::flow_isolation
