#pragma once
#include <map>
#include <string>
#include <variant>
#include <vector>

#include "evolution-streams/domain/flow-rules.hpp"
#include "flow-isolation/domain/selection.hpp"
#include "implementation-requests/domain/model.hpp"
#include "project-workspaces/domain/model.hpp"
#include "shared/external-outcome.hpp"
#include "shared/json.hpp"
#include "shared/result.hpp"

namespace conflux::implementation_requests {

struct RequestDraft {
  std::string projectCode;
  std::string variantId;
  std::string destinationId;
  std::string title;
  std::string brief;
  std::string task;
  std::vector<std::string> sourceCommentIds;
  std::string requestedBy;
};

/** Identity of a work request: the same project/variant/task is the same request. */
std::string requestIdempotencyKey(const std::string& projectCode, const std::string& variantId, const std::string& task);

/** `action: 'create'`. */
struct RequestCreate {
  ImplementationRequest request;
};
/** `action: 'existing'`. */
struct RequestExisting {
  ImplementationRequest request;
};
using RequestPlan = std::variant<RequestCreate, RequestExisting>;

/** The request carried by either plan. */
const ImplementationRequest& requestOf(const RequestPlan& plan);

struct RequestVariant {
  std::string id;
  std::string projectCode;
  std::string tideId;
};

struct RequestContext {
  std::vector<project_workspaces::SpawnDestination> destinations;
  RequestVariant variant;
  /** Comment id -> its projectCode. */
  std::map<std::string, std::string> commentProjects;
  std::vector<ImplementationRequest> existing;
  flow_isolation::FlowSelection selection;
};

/** `{ id, at }`. */
using RequestStamp = evolution_streams::Stamp;

/**
 * Plans a new work request (CF-SPAWN-001). The destination must be one preconfigured for
 * this project; source comments must belong to this project. A request with the same
 * identity is returned as-is instead of creating a duplicate.
 */
Result<RequestPlan> planRequest(const RequestContext& ctx, const RequestDraft& draft, const RequestStamp& stamp);

enum class SpawnAction { Send, Reconcile, None };

}  // namespace conflux::implementation_requests

CONFLUX_ENUM_STRINGS(conflux::implementation_requests::SpawnAction,
                     {conflux::implementation_requests::SpawnAction::Send, "send"},
                     {conflux::implementation_requests::SpawnAction::Reconcile, "reconcile"},
                     {conflux::implementation_requests::SpawnAction::None, "none"})

namespace conflux::implementation_requests {

/**
 * Only requests that are known not to have reached Cc may be sent. Anything that may have
 * been delivered (`requested`, `unknown`) must be reconciled first.
 */
SpawnAction nextSpawnAction(const ImplementationRequest& request);

ImplementationRequest markRequested(const ImplementationRequest& request, const std::string& at);

ImplementationRequest applySpawnOutcome(const ImplementationRequest& request, const ExternalOutcome<SpawnAccepted>& outcome,
                                        const std::string& at);

/** Resolves an uncertain request from Cc's own record of the idempotency key. */
ImplementationRequest applyReconciliation(const ImplementationRequest& request, const SpawnLookup& lookup, const std::string& at);

std::string describeRequestState(RequestState state);

void to_json(Json& j, const RequestPlan& v);

}  // namespace conflux::implementation_requests
