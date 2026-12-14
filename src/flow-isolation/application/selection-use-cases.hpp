#pragma once
#include <memory>
#include <string>

#include "evolution-streams/domain/model.hpp"
#include "flow-isolation/domain/selection-record.hpp"
#include "flow-isolation/domain/selection.hpp"
#include "flow-isolation/ports.hpp"
#include "project-workspaces/domain/model.hpp"
#include "shared/record-store.hpp"
#include "shared/result.hpp"
#include "shared/runtime.hpp"

namespace conflux::flow_isolation {

struct SelectionDeps {
  std::shared_ptr<RecordStore<project_workspaces::ProjectWorkspace>> workspaces;
  std::shared_ptr<RecordStore<evolution_streams::Tide>> tides;
  std::shared_ptr<RecordStore<evolution_streams::Variant>> variants;
  std::shared_ptr<RecordStore<SelectionRecord>> selections;
  std::shared_ptr<CcHarnessGateway> harness;
  std::shared_ptr<Clock> clock;
  std::shared_ptr<IdGenerator> ids;

  SelectionDeps() = default;
  template <class D>
  SelectionDeps(const D& d)  // NOLINT(google-explicit-constructor)
      : workspaces(d.workspaces),
        tides(d.tides),
        variants(d.variants),
        selections(d.selections),
        harness(d.harness),
        clock(d.clock),
        ids(d.ids) {}
};

/** `Pick<SelectionDeps, 'workspaces' | 'tides' | 'variants'>`. */
struct SelectionLookupDeps {
  std::shared_ptr<RecordStore<project_workspaces::ProjectWorkspace>> workspaces;
  std::shared_ptr<RecordStore<evolution_streams::Tide>> tides;
  std::shared_ptr<RecordStore<evolution_streams::Variant>> variants;

  SelectionLookupDeps() = default;
  template <class D>
  SelectionLookupDeps(const D& d)  // NOLINT(google-explicit-constructor)
      : workspaces(d.workspaces), tides(d.tides), variants(d.variants) {}
};

struct SelectionTarget {
  std::string projectCode;
  std::string variantId;
  std::string task;
};

/** `SelectionTarget & { sessionId }`. */
struct SessionSelectionInput : SelectionTarget {
  std::string sessionId;
};

/** Resolves the base/work branch pair for a variant using the project's explicit naming policy. */
Result<FlowSelection> resolveSelection(const SelectionLookupDeps& deps, const SelectionTarget& target);

/**
 * Registers the selection for one Cc session. The outcome is recorded as reported:
 * an undeployed endpoint stays `not_connected`, never `selected`.
 */
Result<SelectionRecord> selectFlowForSession(const SelectionDeps& deps, const SessionSelectionInput& input);

}  // namespace conflux::flow_isolation
