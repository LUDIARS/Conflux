#include "evolution-streams/domain/tide-closure.hpp"

#include "shared/text.hpp"

namespace conflux::evolution_streams {

const Tide& closedTideOf(const TideClosurePlan& plan) {
  return std::visit([](const auto& p) -> const Tide& { return p.tide; }, plan);
}

Result<TideClosurePlan> planTideClosure(const Tide& tide, const TideClosureDraft& draft, const std::string& at) {
  std::string reason = jsTrim(draft.reason);
  std::string closedBy = jsTrim(draft.closedBy);
  if (reason.empty() || utf16Length(draft.reason) > CLOSURE_REASON_LIMIT || closedBy.empty() ||
      utf16Length(draft.closedBy) > CLOSED_BY_LIMIT ||
      (draft.origin != ProposalOrigin::Human && draft.origin != ProposalOrigin::Ai && draft.origin != ProposalOrigin::System)) {
    return fail("invalid_closure", "理由は 1〜" + std::to_string(CLOSURE_REASON_LIMIT) + " 文字、閉じた主体は 1〜" +
                                       std::to_string(CLOSED_BY_LIMIT) + " 文字、origin は human|ai|system で指定してください");
  }
  if (tide.status == TideStatus::Closed && tide.closure) return TideClosurePlan{TideAlreadyClosed{tide}};
  Tide closed = tide;
  closed.status = TideStatus::Closed;
  closed.closure = TideClosure{std::move(reason), draft.origin, std::move(closedBy), at};
  return TideClosurePlan{TideClosed{std::move(closed)}};
}

void to_json(Json& j, const TideClosurePlan& v) {
  j = Json::object();
  j["kind"] = std::holds_alternative<TideClosed>(v) ? "closed" : "already_closed";
  j["tide"] = closedTideOf(v);
}

}  // namespace conflux::evolution_streams
