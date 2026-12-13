#pragma once
#include <string>
#include <vector>

#include "flow-isolation/domain/selection.hpp"
#include "implementation-requests/domain/model.hpp"
#include "project-workspaces/domain/model.hpp"
#include "shared/external-outcome.hpp"
#include "shared/js-record.hpp"
#include "shared/json.hpp"

namespace conflux::implementation_requests {

/** `Pick<SpawnDestination, 'kind' | 'address'>`. */
struct SpawnDestinationRef {
  project_workspaces::SpawnDestinationKind kind = project_workspaces::SpawnDestinationKind::Subsidiary;
  JsRecord<std::string> address;
};

struct SpawnSourceComment {
  std::string id;
  std::string author;
  std::string body;
};

struct SpawnPayload {
  std::string idempotencyKey;
  std::string ccProjectCode;
  SpawnDestinationRef destination;
  flow_isolation::FlowSelection selection;
  std::string title;
  std::string brief;
  std::string requestedBy;
  std::vector<SpawnSourceComment> sourceComments;
};

/** Cc spawn route. Its Cc-side API is not defined yet (see spec/architecture/cc-integration.md). */
class CcSpawnGateway {
 public:
  virtual ~CcSpawnGateway() = default;
  virtual ExternalOutcome<SpawnAccepted> spawn(const SpawnPayload& payload) = 0;
  virtual SpawnLookup lookup(const std::string& idempotencyKey) = 0;
};

inline void to_json(Json& j, const SpawnDestinationRef& v) {
  j = Json::object();
  j["kind"] = v.kind;
  j["address"] = v.address;
}

inline void to_json(Json& j, const SpawnSourceComment& v) {
  j = Json{{"id", v.id}, {"author", v.author}, {"body", v.body}};
}

inline void to_json(Json& j, const SpawnPayload& v) {
  j = Json::object();
  j["idempotencyKey"] = v.idempotencyKey;
  j["ccProjectCode"] = v.ccProjectCode;
  j["destination"] = v.destination;
  j["selection"] = v.selection;
  j["title"] = v.title;
  j["brief"] = v.brief;
  j["requestedBy"] = v.requestedBy;
  j["sourceComments"] = v.sourceComments;
}

}  // namespace conflux::implementation_requests
