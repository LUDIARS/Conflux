#pragma once
#include <memory>
#include <string>

#include "adapters/cc/cc-http-client.hpp"
#include "project-workspaces/ports.hpp"

namespace conflux::adapters::cc {

/**
 * Reads `GET /v1/project-codes`. Assumed response shape (not verified against a deployed Cc):
 * an array of entries, or an object holding the array under `project_codes` / `projects`,
 * each entry carrying `code`. An unrecognised shape is `unknown`, never "enabled".
 */
class HttpCcProjectRegistry : public project_workspaces::CcProjectRegistry {
 public:
  explicit HttpCcProjectRegistry(std::shared_ptr<const CcHttpClient> client);

  project_workspaces::RegistryLookup lookup(const std::string& ccProjectCode) override;

 private:
  std::shared_ptr<const CcHttpClient> client_;
};

}  // namespace conflux::adapters::cc
