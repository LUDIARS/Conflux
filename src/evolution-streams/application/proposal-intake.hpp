#pragma once
#include <cstdint>
#include <memory>
#include <vector>

#include "adoption-decisions/domain/model.hpp"
#include "evolution-streams/application/flow-use-cases.hpp"
#include "evolution-streams/domain/model.hpp"
#include "evolution-streams/domain/proposal-rules.hpp"
#include "shared/result.hpp"

namespace conflux::evolution_streams {

/** `FlowDeps & { decisions }`. */
struct ProposalDeps {
  std::shared_ptr<RecordStore<project_workspaces::ProjectWorkspace>> workspaces;
  std::shared_ptr<RecordStore<Tide>> tides;
  std::shared_ptr<RecordStore<Variant>> variants;
  std::shared_ptr<RecordStore<Revision>> revisions;
  std::shared_ptr<RecordStore<adoption_decisions::AdoptionDecision>> decisions;
  std::shared_ptr<Clock> clock;
  std::shared_ptr<IdGenerator> ids;
  std::shared_ptr<KeyedSerializer> workspacesSerial;

  ProposalDeps() = default;
  template <class D>
  ProposalDeps(const D& d)  // NOLINT(google-explicit-constructor)
      : workspaces(d.workspaces),
        tides(d.tides),
        variants(d.variants),
        revisions(d.revisions),
        decisions(d.decisions),
        clock(d.clock),
        ids(d.ids),
        workspacesSerial(d.workspacesSerial) {}
};

Result<ProposalPlan> receiveProposal(const ProposalDeps& deps, const ProposalDraft& draft);

/**
 * Variants without a decision, or held, count against the capacity. Variants of a closed tide do
 * not: the tide was judged to have no prospect, so its variants no longer compete for a slot.
 */
std::int64_t countActiveVariants(const std::vector<Variant>& variants, const std::vector<adoption_decisions::AdoptionDecision>& decisions,
                                 const std::vector<Tide>& tides);

}  // namespace conflux::evolution_streams
