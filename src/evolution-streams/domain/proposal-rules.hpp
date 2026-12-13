#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include "evolution-streams/domain/flow-rules.hpp"
#include "evolution-streams/domain/model.hpp"
#include "shared/json.hpp"
#include "shared/result.hpp"

namespace conflux::evolution_streams {

struct ProposalDraft {
  std::string proposalId;
  std::string projectCode;
  std::string title;
  std::string summary;
  std::optional<std::string> targetTide;
  ProposalOrigin origin = ProposalOrigin::Human;
  std::vector<std::string> evidence;
};

/** `kind: 'existing'`: a replay of an already registered proposal. */
struct ExistingProposal {
  Tide tide;
  Variant variant;
};
/** `kind: 'created'`. */
struct CreatedProposal {
  Tide tide;
  Variant variant;
  bool createTide = false;
};
using ProposalPlan = std::variant<ExistingProposal, CreatedProposal>;

struct ProposalInput {
  ProposalDraft draft;
  std::vector<Tide> tides;
  std::vector<Variant> variants;
  std::int64_t activeCount = 0;
  std::int64_t limit = 0;
  std::string variantSlug;
  Stamp tideStamp;
  Stamp variantStamp;
};

Result<ProposalPlan> planProposal(const ProposalInput& input);

void to_json(Json& j, const ExistingProposal& v);
void to_json(Json& j, const CreatedProposal& v);
void to_json(Json& j, const ProposalPlan& v);

}  // namespace conflux::evolution_streams
