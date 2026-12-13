#pragma once
#include <string>

#include "flow-isolation/domain/selection.hpp"
#include "shared/external-outcome.hpp"

namespace conflux::flow_isolation {

/** `POST /v1/harness/conflux/select` on Cc (PR #1893, not deployed yet). */
class CcHarnessGateway {
 public:
  virtual ~CcHarnessGateway() = default;
  virtual ExternalOutcome<AcceptedTrue> select(const std::string& sessionId, const FlowSelection& selection) = 0;
};

}  // namespace conflux::flow_isolation
