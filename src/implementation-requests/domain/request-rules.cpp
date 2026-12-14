#include "implementation-requests/domain/request-rules.hpp"

#include <algorithm>

#include "shared/text.hpp"
#include "augur/contract_runtime.hpp" /* augur-inject:import:93c1e3ae */
#include "../../../contracts/next-spawn-action.contract.hpp" /* augur-inject:contract-predicate:129fd845 */

namespace conflux::implementation_requests {

std::string requestIdempotencyKey(const std::string& projectCode, const std::string& variantId, const std::string& task) {
  return "cf-spawn:" + projectCode + ":" + variantId + ":" + task;
}

const ImplementationRequest& requestOf(const RequestPlan& plan) {
  return std::visit([](const auto& p) -> const ImplementationRequest& { return p.request; }, plan);
}

Result<RequestPlan> planRequest(const RequestContext& ctx, const RequestDraft& draft, const RequestStamp& stamp) {
  if (ctx.variant.projectCode != draft.projectCode || ctx.variant.id != draft.variantId) {
    return fail("variant_not_found", "依頼対象の亜流がこのプロジェクトにありません");
  }
  if (std::none_of(ctx.destinations.begin(), ctx.destinations.end(),
                   [&](const project_workspaces::SpawnDestination& d) { return d.id == draft.destinationId; })) {
    return fail("destination_not_configured", "spawn 先がこのプロジェクトで事前設定されていません");
  }
  if (jsTrim(draft.title).empty() || jsTrim(draft.brief).empty()) {
    return fail("missing_field", "依頼の題名と改善内容を入力してください");
  }
  if (jsTrim(draft.requestedBy).empty()) return fail("missing_author", "依頼者名を入力してください");
  for (const auto& id : draft.sourceCommentIds) {
    const auto it = ctx.commentProjects.find(id);
    if (it == ctx.commentProjects.end() || it->second != draft.projectCode) {
      return fail("invalid_sources", "元コメントは同じプロジェクトのものに限ります");
    }
  }
  const std::string key = requestIdempotencyKey(draft.projectCode, draft.variantId, draft.task);
  const auto same = std::find_if(ctx.existing.begin(), ctx.existing.end(),
                                 [&](const ImplementationRequest& r) { return r.idempotencyKey == key; });
  if (same != ctx.existing.end()) return RequestPlan{RequestExisting{*same}};
  ImplementationRequest request;
  request.id = stamp.id;
  request.projectCode = draft.projectCode;
  request.tideId = ctx.variant.tideId;
  request.variantId = draft.variantId;
  request.destinationId = draft.destinationId;
  request.title = jsTrim(draft.title);
  request.brief = jsTrim(draft.brief);
  request.task = draft.task;
  request.sourceCommentIds = draft.sourceCommentIds;
  request.selection = ctx.selection;
  request.idempotencyKey = key;
  request.requestedBy = jsTrim(draft.requestedBy);
  request.state = RequestState::Pending;
  request.createdAt = stamp.at;
  request.updatedAt = stamp.at;
  return RequestPlan{RequestCreate{std::move(request)}};
}

SpawnAction nextSpawnAction(const ImplementationRequest& request) { return ::augur::invoke_observed(::augur::ContractSpec{"C-10", "1c5d07e1", "src/implementation-requests/domain/request-rules.cpp:58"}, contracts::next_spawn_action_checks, [&]() -> SpawnAction { /* augur-inject:contract-wrap:1c5d07e1 */
  switch (request.state) {
    case RequestState::Pending:
    case RequestState::NotSent:
      return SpawnAction::Send;
    case RequestState::Requested:
    case RequestState::Unknown:
      return SpawnAction::Reconcile;
    case RequestState::Spawned:
    case RequestState::Rejected:
      return SpawnAction::None;
  }
  return SpawnAction::None;
}, request); /* augur-inject:contract-end:1c5d07e1 */ }

ImplementationRequest markRequested(const ImplementationRequest& request, const std::string& at) {
  ImplementationRequest next = request;
  next.state = RequestState::Requested;
  next.updatedAt = at;
  return next;
}

ImplementationRequest applySpawnOutcome(const ImplementationRequest& request, const ExternalOutcome<SpawnAccepted>& outcome,
                                        const std::string& at) {
  ImplementationRequest next = request;
  next.updatedAt = at;
  if (const auto* accepted = std::get_if<Accepted<SpawnAccepted>>(&outcome)) {
    next.state = RequestState::Spawned;
    next.ccSessionId = accepted->value.sessionId;
    if (accepted->value.runId && !accepted->value.runId->empty()) next.ccRunId = accepted->value.runId;
    next.attempts.push_back(RequestAttempt{at, AttemptResult::Accepted, std::nullopt});
  } else if (const auto* rejected = std::get_if<Rejected>(&outcome)) {
    next.state = RequestState::Rejected;
    next.attempts.push_back(RequestAttempt{at, AttemptResult::Rejected, rejected->detail});
  } else if (const auto* notConnected = std::get_if<NotConnected>(&outcome)) {
    next.state = RequestState::NotSent;
    next.attempts.push_back(RequestAttempt{at, AttemptResult::NotConnected, notConnected->reason});
  } else {
    next.state = RequestState::Unknown;
    next.attempts.push_back(RequestAttempt{at, AttemptResult::Unknown, std::get<UnknownOutcome>(outcome).reason});
  }
  return next;
}

ImplementationRequest applyReconciliation(const ImplementationRequest& request, const SpawnLookup& lookup, const std::string& at) {
  ImplementationRequest next = request;
  next.updatedAt = at;
  if (const auto* found = std::get_if<SpawnFound>(&lookup)) {
    next.state = RequestState::Spawned;
    next.ccSessionId = found->sessionId;
    if (found->runId && !found->runId->empty()) next.ccRunId = found->runId;
    next.attempts.push_back(RequestAttempt{at, AttemptResult::ReconciledFound, std::nullopt});
  } else if (std::holds_alternative<SpawnAbsent>(lookup)) {
    // Cc confirms it never started a session for this key, so a later send is safe.
    next.state = RequestState::NotSent;
    next.attempts.push_back(RequestAttempt{at, AttemptResult::ReconciledAbsent, std::nullopt});
  } else {
    next.attempts.push_back(RequestAttempt{at, AttemptResult::ReconcileFailed, std::get<SpawnUnavailable>(lookup).reason});
  }
  return next;
}

std::string describeRequestState(RequestState state) {
  switch (state) {
    case RequestState::Pending: return "未送信";
    case RequestState::Requested: return "Cc へ送信中 (応答未記録・照合が必要)";
    case RequestState::Spawned: return "Cc セッション起動済み";
    case RequestState::Rejected: return "Cc が拒否";
    case RequestState::Unknown: return "起動結果不明 (照合が必要)";
    case RequestState::NotSent: return "Cc spawn 経路未接続 (未送信)";
  }
  return "";
}

void to_json(Json& j, const RequestPlan& v) {
  j = Json::object();
  j["action"] = std::holds_alternative<RequestCreate>(v) ? "create" : "existing";
  j["request"] = requestOf(v);
}

}  // namespace conflux::implementation_requests
