#pragma once
#include <string>
#include <variant>

#include "evolution-streams/domain/model.hpp"
#include "shared/json.hpp"
#include "shared/result.hpp"

namespace conflux::evolution_streams {

struct TideClosureDraft {
  std::string reason;
  ProposalOrigin origin = ProposalOrigin::Human;
  std::string closedBy;
};

/** UTF-16 code units, as the TypeScript `.length` limits. */
inline constexpr std::size_t CLOSURE_REASON_LIMIT = 2000;
inline constexpr std::size_t CLOSED_BY_LIMIT = 256;

/** `kind: 'closed'`; `tide.closure` is always present. */
struct TideClosed {
  Tide tide;
};
/** `kind: 'already_closed'`; `tide.closure` is the first recorded closure. */
struct TideAlreadyClosed {
  Tide tide;
};
using TideClosurePlan = std::variant<TideClosed, TideAlreadyClosed>;

/** The (closed) tide carried by either plan. */
const Tide& closedTideOf(const TideClosurePlan& plan);

/**
 * Closes a tide judged to have no prospect (CF-TIDE-CLOSE-001). Closing is one-way and
 * idempotent: a tide that is already closed keeps its first closure, whatever the new draft says.
 */
Result<TideClosurePlan> planTideClosure(const Tide& tide, const TideClosureDraft& draft, const std::string& at);

void to_json(Json& j, const TideClosurePlan& v);

}  // namespace conflux::evolution_streams
