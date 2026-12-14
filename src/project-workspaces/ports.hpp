#pragma once
#include <string>

#include "project-workspaces/domain/flow-observation.hpp"

namespace conflux::project_workspaces {

/** Read-only view of Cc's project registry (`GET /v1/project-codes`). */
class CcProjectRegistry {
 public:
  virtual ~CcProjectRegistry() = default;
  virtual RegistryLookup lookup(const std::string& ccProjectCode) = 0;
};

}  // namespace conflux::project_workspaces
