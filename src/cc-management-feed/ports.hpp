#pragma once
#include "cc-management-feed/domain/model.hpp"
#include "shared/external-outcome.hpp"

namespace conflux::cc_management_feed {

/** `{ created: boolean }` accepted by Cc. */
struct EventCreated {
  bool created = false;
};

/** Cc `POST /v1/management/events` (Cc spec/feature/cdgd-management.md CC-MGMT-02). */
class CcManagementEventsGateway {
 public:
  virtual ~CcManagementEventsGateway() = default;
  virtual ExternalOutcome<EventCreated> send(const ManagementSignal& signal) = 0;
};

}  // namespace conflux::cc_management_feed
