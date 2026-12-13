#pragma once
#include <memory>
#include <string>

#include "evolution-streams/domain/model.hpp"
#include "flow-isolation/domain/selection-record.hpp"
#include "flow-isolation/ports.hpp"
#include "implementation-requests/domain/model.hpp"
#include "implementation-requests/domain/request-rules.hpp"
#include "implementation-requests/ports.hpp"
#include "play-feedback/domain/model.hpp"
#include "project-workspaces/domain/model.hpp"
#include "shared/record-store.hpp"
#include "shared/result.hpp"
#include "shared/runtime.hpp"

namespace conflux::implementation_requests {

/** `SelectionDeps & { comments, requests, spawner }`. */
struct RequestDeps {
  std::shared_ptr<RecordStore<project_workspaces::ProjectWorkspace>> workspaces;
  std::shared_ptr<RecordStore<evolution_streams::Tide>> tides;
  std::shared_ptr<RecordStore<evolution_streams::Variant>> variants;
  std::shared_ptr<RecordStore<flow_isolation::SelectionRecord>> selections;
  std::shared_ptr<flow_isolation::CcHarnessGateway> harness;
  std::shared_ptr<Clock> clock;
  std::shared_ptr<IdGenerator> ids;
  std::shared_ptr<RecordStore<play_feedback::Comment>> comments;
  std::shared_ptr<RecordStore<ImplementationRequest>> requests;
  std::shared_ptr<CcSpawnGateway> spawner;

  RequestDeps() = default;
  template <class D>
  RequestDeps(const D& d)  // NOLINT(google-explicit-constructor)
      : workspaces(d.workspaces),
        tides(d.tides),
        variants(d.variants),
        selections(d.selections),
        harness(d.harness),
        clock(d.clock),
        ids(d.ids),
        comments(d.comments),
        requests(d.requests),
        spawner(d.spawner) {}
};

/**
 * Turns a chosen improvement into a Cc session at a preconfigured destination, carrying
 * the flow selection and source comments, then registers the flow on the Cc harness.
 */
Result<ImplementationRequest> requestImplementation(const RequestDeps& deps, const RequestDraft& draft);

struct ReconcileInput {
  std::string projectCode;
  std::string requestId;
  bool resendIfAbsent = false;
};

/** Resolves a request whose spawn result is uncertain; resends only after Cc confirms absence. */
Result<ImplementationRequest> reconcileRequest(const RequestDeps& deps, const ReconcileInput& input);

}  // namespace conflux::implementation_requests
