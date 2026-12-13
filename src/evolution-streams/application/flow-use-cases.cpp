#include "evolution-streams/application/flow-use-cases.hpp"

#include "project-workspaces/application/workspace-use-cases.hpp"

namespace conflux::evolution_streams {

using project_workspaces::requireWorkspace;

Result<Tide> createTide(const FlowDeps& deps, const TideDraft& draft) {
  return deps.workspacesSerial->run(draft.projectCode, [&]() -> Result<Tide> {
    auto ws = requireWorkspace(deps.workspaces, draft.projectCode);
    if (!ws) return ws.failure();
    const auto existing = deps.tides->listByProject(draft.projectCode);
    const Stamp stamp{deps.ids->next("tide"), deps.clock->now()};
    auto planned = planTide(existing, draft, stamp);
    if (!planned) return planned;
    deps.tides->put(planned.value());
    return planned;
  });
}

Result<Variant> createVariant(const FlowDeps& deps, const VariantDraft& draft) {
  return deps.workspacesSerial->run(draft.projectCode, [&]() -> Result<Variant> {
    auto ws = requireWorkspace(deps.workspaces, draft.projectCode);
    if (!ws) return ws.failure();
    const auto tides = deps.tides->listByProject(draft.projectCode);
    const auto variants = deps.variants->listByProject(draft.projectCode);
    const Stamp stamp{deps.ids->next("variant"), deps.clock->now()};
    auto planned = planVariant(tides, variants, draft, stamp);
    if (!planned) return planned;
    deps.variants->put(planned.value());
    return planned;
  });
}

Result<Variant> requireVariant(const std::shared_ptr<RecordStore<Variant>>& variants, const std::string& projectCode, const std::string& variantId) {
  auto variant = variants->get(variantId);
  if (variant && variant->projectCode == projectCode) return *std::move(variant);
  return fail("variant_not_found", "指定した亜流がこのプロジェクトにありません");
}

Result<Tide> requireTide(const std::shared_ptr<RecordStore<Tide>>& tides, const std::string& projectCode, const std::string& tideId) {
  auto tide = tides->get(tideId);
  if (tide && tide->projectCode == projectCode) return *std::move(tide);
  return fail("tide_not_found", "指定した潮流がこのプロジェクトにありません");
}

Result<Revision> recordRevision(const FlowDeps& deps, const RevisionDraft& draft) {
  return deps.workspacesSerial->run(draft.projectCode, [&]() -> Result<Revision> {
    auto variant = requireVariant(deps.variants, draft.projectCode, draft.variantId);
    if (!variant) return variant.failure();
    const Stamp stamp{deps.ids->next("rev"), deps.clock->now()};
    auto planned = planRevision(variant.value(), draft, stamp);
    if (!planned) return planned.failure();
    deps.revisions->put(planned.value().revision);
    deps.variants->put(planned.value().variant);
    return planned.value().revision;
  });
}

}  // namespace conflux::evolution_streams
