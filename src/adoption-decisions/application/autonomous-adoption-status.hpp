#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "adoption-decisions/domain/model.hpp"
#include "evolution-streams/domain/model.hpp"
#include "project-workspaces/domain/autonomous-adoption-policy.hpp"
#include "project-workspaces/domain/model.hpp"
#include "shared/json.hpp"
#include "shared/record-store.hpp"
#include "shared/result.hpp"
#include "shared/runtime.hpp"
#include "shared/serial-by-key.hpp"

namespace conflux::adoption_decisions {

/** `WorkspaceDeps & { tides, variants, decisions }`. */
struct AdoptionStatusDeps {
  std::shared_ptr<RecordStore<project_workspaces::ProjectWorkspace>> workspaces;
  std::shared_ptr<RecordStore<evolution_streams::Tide>> tides;
  std::shared_ptr<RecordStore<evolution_streams::Variant>> variants;
  std::shared_ptr<RecordStore<AdoptionDecision>> decisions;
  std::shared_ptr<Clock> clock;
  std::shared_ptr<KeyedSerializer> workspacesSerial;

  AdoptionStatusDeps() = default;
  template <class D>
  AdoptionStatusDeps(const D& d)  // NOLINT(google-explicit-constructor)
      : workspaces(d.workspaces),
        tides(d.tides),
        variants(d.variants),
        decisions(d.decisions),
        clock(d.clock),
        workspacesSerial(d.workspacesSerial) {}
};

struct ProposalEntry {
  std::string proposalId;
  std::string tideId;
  std::string variantId;
};

struct AutonomousAdoptionStatus {
  project_workspaces::AutonomousAdoptionPolicy policy;
  std::int64_t activeCount = 0;
  std::vector<ProposalEntry> proposals;
  std::vector<AdoptionDecision> decisions;
};

Result<AutonomousAdoptionStatus> readAutonomousAdoptionStatus(const AdoptionStatusDeps& deps, const std::string& projectCode);

void to_json(Json& j, const ProposalEntry& v);
void to_json(Json& j, const AutonomousAdoptionStatus& v);

}  // namespace conflux::adoption_decisions
