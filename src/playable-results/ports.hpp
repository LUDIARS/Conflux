#pragma once
#include <optional>
#include <string>
#include <vector>

#include "playable-results/domain/deploy-authorization.hpp"
#include "shared/external-outcome.hpp"
#include "shared/json.hpp"

namespace conflux::playable_results {

struct BuildRequestPayload {
  std::string dedupeKey;
  std::string ccProjectCode;
  std::string tide;
  std::string variant;
  std::string commit;
  std::optional<std::string> branch;
  std::vector<std::string> platforms;
};

/** Asks the Cc hook layer to run a build. Cc owns the build execution. */
class BuildTriggerGateway {
 public:
  virtual ~BuildTriggerGateway() = default;
  virtual ExternalOutcome<AcceptedTrue> requestBuild(const BuildRequestPayload& payload) = 0;
};

/** Resolves who is calling and which roles Cc grants them. */
class CcIdentityGateway {
 public:
  virtual ~CcIdentityGateway() = default;
  virtual IdentityVerification verify(const std::optional<std::string>& actorToken) = 0;
};

struct DeployPayload {
  std::string deploymentId;
  std::string environment;
  std::string artifactUri;
  std::optional<std::string> artifactSha256;
};

class DeployGateway {
 public:
  virtual ~DeployGateway() = default;
  virtual ExternalOutcome<AcceptedTrue> deploy(const DeployPayload& payload) = 0;
};

inline void to_json(Json& j, const BuildRequestPayload& v) {
  j = Json::object();
  j["dedupeKey"] = v.dedupeKey;
  j["ccProjectCode"] = v.ccProjectCode;
  j["tide"] = v.tide;
  j["variant"] = v.variant;
  j["commit"] = v.commit;
  putOpt(j, "branch", v.branch);
  j["platforms"] = v.platforms;
}

inline void to_json(Json& j, const DeployPayload& v) {
  j = Json::object();
  j["deploymentId"] = v.deploymentId;
  j["environment"] = v.environment;
  j["artifactUri"] = v.artifactUri;
  putOpt(j, "artifactSha256", v.artifactSha256);
}

}  // namespace conflux::playable_results
