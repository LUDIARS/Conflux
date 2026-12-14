#include "project-workspaces/domain/model.hpp"

#include <stdexcept>

namespace conflux::project_workspaces {

const char* flowObservationState(const FlowObservation& observation) {
  switch (observation.index()) {
    case 0: return "enabled";
    case 1: return "disabled";
    case 2: return "not_connected";
    default: return "unknown";
  }
}

void to_json(Json& j, const SpawnDestination& v) {
  j = Json::object();
  j["id"] = v.id;
  j["kind"] = v.kind;
  j["label"] = v.label;
  j["address"] = v.address;
}
void from_json(const Json& j, SpawnDestination& v) {
  getReq(j, "id", v.id);
  getReq(j, "kind", v.kind);
  getReq(j, "label", v.label);
  getReq(j, "address", v.address);
}

void to_json(Json& j, const RatingItem& v) {
  j = Json::object();
  j["key"] = v.key;
  j["label"] = v.label;
}
void from_json(const Json& j, RatingItem& v) {
  getReq(j, "key", v.key);
  getReq(j, "label", v.label);
}

void to_json(Json& j, const RatingScale& v) {
  j = Json::object();
  j["min"] = jsonNumber(v.min);
  j["max"] = jsonNumber(v.max);
  j["items"] = v.items;
}
void from_json(const Json& j, RatingScale& v) {
  getReq(j, "min", v.min);
  getReq(j, "max", v.max);
  getReq(j, "items", v.items);
}

void to_json(Json& j, const BuildSettings& v) {
  j = Json::object();
  j["triggers"] = v.triggers;
  j["platforms"] = v.platforms;
}
void from_json(const Json& j, BuildSettings& v) {
  getReq(j, "triggers", v.triggers);
  getReq(j, "platforms", v.platforms);
}

void to_json(Json& j, const DeploySettings& v) {
  j = Json::object();
  j["environments"] = v.environments;
  j["managerRoles"] = v.managerRoles;
}
void from_json(const Json& j, DeploySettings& v) {
  getReq(j, "environments", v.environments);
  getReq(j, "managerRoles", v.managerRoles);
}

void to_json(Json& j, const FlowObservation& v) {
  j = Json::object();
  j["state"] = flowObservationState(v);
  if (const auto* e = std::get_if<FlowEnabled>(&v)) {
    j["observedAt"] = e->observedAt;
  } else if (const auto* d = std::get_if<FlowDisabled>(&v)) {
    j["observedAt"] = d->observedAt;
  } else if (const auto* n = std::get_if<FlowNotConnected>(&v)) {
    putOpt(j, "observedAt", n->observedAt);
    j["reason"] = n->reason;
  } else {
    const auto& u = std::get<FlowUnknown>(v);
    putOpt(j, "observedAt", u.observedAt);
    j["reason"] = u.reason;
  }
}
void from_json(const Json& j, FlowObservation& v) {
  std::string state;
  getReq(j, "state", state);
  if (state == "enabled" || state == "disabled") {
    std::string observedAt;
    getReq(j, "observedAt", observedAt);
    if (state == "enabled") v = FlowEnabled{observedAt};
    else v = FlowDisabled{observedAt};
  } else if (state == "not_connected" || state == "unknown") {
    std::optional<std::string> observedAt;
    std::string reason;
    getOpt(j, "observedAt", observedAt);
    getReq(j, "reason", reason);
    if (state == "not_connected") v = FlowNotConnected{observedAt, reason};
    else v = FlowUnknown{observedAt, reason};
  } else {
    throw std::runtime_error("unknown FlowObservation state: " + state);
  }
}

void to_json(Json& j, const ProjectWorkspace& v) {
  j = Json::object();
  j["id"] = v.id;
  j["projectCode"] = v.projectCode;
  j["name"] = v.name;
  j["ccProjectCode"] = v.ccProjectCode;
  putOpt(j, "branchNaming", v.branchNaming);
  j["spawnDestinations"] = v.spawnDestinations;
  putOpt(j, "ratingScale", v.ratingScale);
  j["build"] = v.build;
  j["deploy"] = v.deploy;
  j["debugIntake"] = v.debugIntake;
  putOpt(j, "autonomousAdoption", v.autonomousAdoption);
  j["flowObservation"] = v.flowObservation;
  j["createdAt"] = v.createdAt;
  j["updatedAt"] = v.updatedAt;
  v.keyOrder.apply(j);
}
void from_json(const Json& j, ProjectWorkspace& v) {
  getReq(j, "id", v.id);
  getReq(j, "projectCode", v.projectCode);
  getReq(j, "name", v.name);
  getReq(j, "ccProjectCode", v.ccProjectCode);
  getOpt(j, "branchNaming", v.branchNaming);
  getReq(j, "spawnDestinations", v.spawnDestinations);
  getOpt(j, "ratingScale", v.ratingScale);
  getReq(j, "build", v.build);
  getReq(j, "deploy", v.deploy);
  getReq(j, "debugIntake", v.debugIntake);
  getOpt(j, "autonomousAdoption", v.autonomousAdoption);
  getReq(j, "flowObservation", v.flowObservation);
  getReq(j, "createdAt", v.createdAt);
  getReq(j, "updatedAt", v.updatedAt);
  v.keyOrder.capture(j);
}

}  // namespace conflux::project_workspaces
