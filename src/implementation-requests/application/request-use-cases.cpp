#include "implementation-requests/application/request-use-cases.hpp"

#include <map>
#include <vector>

#include "evolution-streams/application/flow-use-cases.hpp"
#include "flow-isolation/application/selection-use-cases.hpp"
#include "project-workspaces/application/workspace-use-cases.hpp"
#include "project-workspaces/domain/workspace-rules.hpp"

namespace conflux::implementation_requests {

using evolution_streams::requireVariant;
using flow_isolation::resolveSelection;
using flow_isolation::selectFlowForSession;
using play_feedback::Comment;
using project_workspaces::requireWorkspace;

namespace {

std::string authorName(const Comment& c) {
  if (const auto* human = std::get_if<play_feedback::HumanAuthor>(&c.author)) return human->name;
  return "AI整理 (" + std::get<play_feedback::AiSummaryAuthor>(c.author).agent + ")";
}

ImplementationRequest send(const RequestDeps& deps, const ImplementationRequest& request) {
  const auto ws = deps.workspaces->get(request.projectCode);
  const auto destination = ws ? project_workspaces::findDestination(*ws, request.destinationId) : std::nullopt;
  if (!ws || !destination) {
    // Settings changed after the request was stored; nothing is sent.
    const auto at = deps.clock->now();
    ImplementationRequest blocked = request;
    blocked.state = RequestState::NotSent;
    blocked.attempts.push_back(RequestAttempt{at, AttemptResult::NotConnected, "spawn 先の設定が見つかりません"});
    blocked.updatedAt = at;
    deps.requests->put(blocked);
    return blocked;
  }
  const auto inFlight = markRequested(request, deps.clock->now());
  deps.requests->put(inFlight);
  std::vector<SpawnSourceComment> sourceComments;
  {
    std::vector<std::optional<Comment>> comments;
    for (const auto& id : request.sourceCommentIds) comments.push_back(deps.comments->get(id));
    for (const auto& c : comments) {
      if (c) sourceComments.push_back(SpawnSourceComment{c->id, authorName(*c), c->body});
    }
  }
  SpawnPayload payload;
  payload.idempotencyKey = request.idempotencyKey;
  payload.ccProjectCode = ws->ccProjectCode;
  payload.destination = SpawnDestinationRef{destination->kind, destination->address};
  payload.selection = request.selection;
  payload.title = request.title;
  payload.brief = request.brief;
  payload.requestedBy = request.requestedBy;
  payload.sourceComments = std::move(sourceComments);
  const auto outcome = deps.spawner->spawn(payload);
  auto updated = applySpawnOutcome(inFlight, outcome, deps.clock->now());
  if (updated.state == RequestState::Spawned && updated.ccSessionId && !updated.ccSessionId->empty()) {
    flow_isolation::SessionSelectionInput selectInput;
    selectInput.projectCode = request.projectCode;
    selectInput.variantId = request.variantId;
    selectInput.task = request.task;
    selectInput.sessionId = *updated.ccSessionId;
    const auto selected = selectFlowForSession(deps, selectInput);
    if (selected) updated.harnessSelection = selected.value().state;
  }
  deps.requests->put(updated);
  return updated;
}

}  // namespace

Result<ImplementationRequest> requestImplementation(const RequestDeps& deps, const RequestDraft& draft) {
  auto ws = requireWorkspace(deps.workspaces, draft.projectCode);
  if (!ws) return ws.failure();
  auto variant = requireVariant(deps.variants, draft.projectCode, draft.variantId);
  if (!variant) return variant.failure();
  auto selection = resolveSelection(deps, flow_isolation::SelectionTarget{draft.projectCode, draft.variantId, draft.task});
  if (!selection) return selection.failure();
  const auto comments = deps.comments->listByProject(draft.projectCode);
  std::map<std::string, std::string> commentProjects;
  for (const auto& c : comments) commentProjects[c.id] = c.projectCode;
  for (const auto& id : draft.sourceCommentIds) {
    if (commentProjects.count(id) == 0) {
      const auto other = deps.comments->get(id);
      if (other) commentProjects[id] = other->projectCode;
    }
  }
  RequestContext ctx;
  ctx.destinations = ws.value().spawnDestinations;
  ctx.variant = RequestVariant{variant.value().id, variant.value().projectCode, variant.value().tideId};
  ctx.commentProjects = std::move(commentProjects);
  ctx.existing = deps.requests->listByProject(draft.projectCode);
  ctx.selection = selection.value();
  const RequestStamp stamp{deps.ids->next("request"), deps.clock->now()};
  auto plan = planRequest(ctx, draft, stamp);
  if (!plan) return plan.failure();
  const auto request = requestOf(plan.value());
  if (std::holds_alternative<RequestCreate>(plan.value())) deps.requests->put(request);
  // An existing request is only resent when it is known not to have reached Cc.
  if (nextSpawnAction(request) != SpawnAction::Send) return request;
  return send(deps, request);
}

Result<ImplementationRequest> reconcileRequest(const RequestDeps& deps, const ReconcileInput& input) {
  const auto request = deps.requests->get(input.requestId);
  if (!request || request->projectCode != input.projectCode) return fail("request_not_found", "依頼がこのプロジェクトにありません");
  const auto action = nextSpawnAction(*request);
  if (action == SpawnAction::None) return *request;
  if (action == SpawnAction::Send) return input.resendIfAbsent ? send(deps, *request) : *request;
  const auto lookup = deps.spawner->lookup(request->idempotencyKey);
  const auto reconciled = applyReconciliation(*request, lookup, deps.clock->now());
  deps.requests->put(reconciled);
  if (reconciled.state == RequestState::NotSent && input.resendIfAbsent) return send(deps, reconciled);
  return reconciled;
}

}  // namespace conflux::implementation_requests
