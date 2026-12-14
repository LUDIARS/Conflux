#pragma once
#include <memory>
#include <string>

#include "evolution-streams/domain/flow-rules.hpp"
#include "evolution-streams/domain/model.hpp"
#include "project-workspaces/domain/model.hpp"
#include "shared/record-store.hpp"
#include "shared/result.hpp"
#include "shared/runtime.hpp"
#include "shared/serial-by-key.hpp"

namespace conflux::evolution_streams {

/** `{ workspaces, tides, variants, revisions, clock, ids }`; `workspacesSerial` is the `serialByKey(deps.workspaces, …)` scope. */
struct FlowDeps {
  std::shared_ptr<RecordStore<project_workspaces::ProjectWorkspace>> workspaces;
  std::shared_ptr<RecordStore<Tide>> tides;
  std::shared_ptr<RecordStore<Variant>> variants;
  std::shared_ptr<RecordStore<Revision>> revisions;
  std::shared_ptr<Clock> clock;
  std::shared_ptr<IdGenerator> ids;
  std::shared_ptr<KeyedSerializer> workspacesSerial;

  FlowDeps() = default;
  template <class D>
  FlowDeps(const D& d)  // NOLINT(google-explicit-constructor)
      : workspaces(d.workspaces),
        tides(d.tides),
        variants(d.variants),
        revisions(d.revisions),
        clock(d.clock),
        ids(d.ids),
        workspacesSerial(d.workspacesSerial) {}
};

Result<Tide> createTide(const FlowDeps& deps, const TideDraft& draft);

Result<Variant> createVariant(const FlowDeps& deps, const VariantDraft& draft);

Result<Variant> requireVariant(const std::shared_ptr<RecordStore<Variant>>& variants, const std::string& projectCode, const std::string& variantId);

Result<Tide> requireTide(const std::shared_ptr<RecordStore<Tide>>& tides, const std::string& projectCode, const std::string& tideId);

/** Appends a revision to one variant and applies its rule changes to that variant only. */
Result<Revision> recordRevision(const FlowDeps& deps, const RevisionDraft& draft);

}  // namespace conflux::evolution_streams
