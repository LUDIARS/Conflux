#pragma once
#include <memory>
#include <string>

#include "cc-management-feed/domain/model.hpp"
#include "evolution-streams/application/flow-use-cases.hpp"
#include "evolution-streams/domain/tide-closure.hpp"
#include "shared/result.hpp"

namespace conflux::evolution_streams {

/** `FlowDeps & SignalQueueDeps`. */
struct TideClosureDeps {
  std::shared_ptr<RecordStore<project_workspaces::ProjectWorkspace>> workspaces;
  std::shared_ptr<RecordStore<Tide>> tides;
  std::shared_ptr<RecordStore<Variant>> variants;
  std::shared_ptr<RecordStore<Revision>> revisions;
  std::shared_ptr<RecordStore<cc_management_feed::OutboxEntry>> signals;
  std::shared_ptr<Clock> clock;
  std::shared_ptr<IdGenerator> ids;
  std::shared_ptr<KeyedSerializer> workspacesSerial;
  std::shared_ptr<KeyedSerializer> signalsSerial;

  TideClosureDeps() = default;
  template <class D>
  TideClosureDeps(const D& d)  // NOLINT(google-explicit-constructor)
      : workspaces(d.workspaces),
        tides(d.tides),
        variants(d.variants),
        revisions(d.revisions),
        signals(d.signals),
        clock(d.clock),
        ids(d.ids),
        workspacesSerial(d.workspacesSerial),
        signalsSerial(d.signalsSerial) {}
};

/**
 * Closes the tide named by slug and queues `tide-closed` for the Cc management feed after the
 * save. A repeated close returns the first closure and re-queues its (idempotent) signal, so a
 * failed outbox write is repaired by the retry.
 */
Result<TideClosurePlan> closeTide(const TideClosureDeps& deps, const std::string& projectCode, const std::string& slug,
                                  const TideClosureDraft& draft);

}  // namespace conflux::evolution_streams
