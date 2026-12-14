#include "adapters/http/api/workspace-api.hpp"

#include <algorithm>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

#include "adapters/http/request-parsing.hpp"
#include "adapters/http/responses.hpp"
#include "evolution-streams/application/project-overview.hpp"
#include "project-workspaces/application/workspace-use-cases.hpp"
#include "project-workspaces/domain/workspace-rules.hpp"
#include "shared/js-number.hpp"

namespace conflux::adapters::http {

namespace {

using namespace project_workspaces;

/*
 * TS passed the request body's members to planWorkspace unchecked (`as never`); planWorkspace's own
 * checks then refused bad values. The typed input below keeps that split: values outside a string
 * union become the enum's `Unrecognized` member (refused by planWorkspace with the TS error code),
 * numbers that are not numbers become NaN (refused as non-integers), and the shapes TS would have
 * crashed on (a TypeError, answered 500) throw std::runtime_error. Extra members of nested objects
 * are not kept (the typed records have no place for them).
 */

[[noreturn]] void typeError(const std::string& what) { throw std::runtime_error("TypeError: " + what); }

const Json* field(const Json& o, const char* key) {
  if (!o.is_object()) return nullptr;
  auto it = o.find(key);
  return it == o.end() ? nullptr : &*it;
}

/** `String(v)` for the primitives a regex test or template literal would see. */
std::string jsString(const Json* v) {
  if (v == nullptr) return "undefined";
  if (v->is_string()) return v->get<std::string>();
  if (v->is_null()) return "null";
  if (v->is_boolean()) return v->get<bool>() ? "true" : "false";
  if (v->is_number()) return jsNumberToString(v->get<double>());
  if (v->is_array()) {
    std::string out;
    bool first = true;
    for (const auto& e : *v) {
      if (!first) out += ",";
      first = false;
      if (!e.is_null()) out += jsString(&e);
    }
    return out;
  }
  return "[object Object]";
}

/** A member a string method (`.trim()`) is called on. */
std::string requireString(const Json* v, const char* what) {
  if (v == nullptr || !v->is_string()) typeError(std::string(what) + " is not a string");
  return v->get<std::string>();
}

/** A member array methods (`.some`, `.map`, `.length`) are called on. */
const Json& requireArray(const Json* v, const char* what) {
  if (v == nullptr || !v->is_array()) typeError(std::string(what) + " is not an array");
  return *v;
}

std::vector<std::string> stringArray(const Json* v, const char* what) {
  std::vector<std::string> out;
  for (const auto& e : requireArray(v, what)) out.push_back(requireString(&e, what));
  return out;
}

double jsNumberOrNaN(const Json* v) { return v != nullptr && v->is_number() ? v->get<double>() : std::numeric_limits<double>::quiet_NaN(); }

evolution_streams::BranchNamingPolicy branchNamingFrom(const Json& v) {
  evolution_streams::BranchNamingPolicy policy;
  policy.evolutionPrefix = jsString(field(v, "evolutionPrefix"));
  policy.workPrefix = jsString(field(v, "workPrefix"));
  const Json* mainline = field(v, "mainline");
  policy.mainline = mainline != nullptr && mainline->is_string()
                        ? parseEnum<evolution_streams::MainlineNaming>(mainline->get<std::string>()).value_or(evolution_streams::MainlineNaming::Unrecognized)
                        : evolution_streams::MainlineNaming::Unrecognized;
  return policy;
}

SpawnDestination destinationFrom(const Json& d) {
  if (d.is_null()) typeError("Cannot read properties of null (reading 'id')");
  SpawnDestination out;
  out.id = jsString(field(d, "id"));
  const Json* kind = field(d, "kind");
  out.kind = kind != nullptr && kind->is_string() ? parseEnum<SpawnDestinationKind>(kind->get<std::string>()).value_or(SpawnDestinationKind::Unrecognized)
                                                  : SpawnDestinationKind::Unrecognized;
  if (out.kind == SpawnDestinationKind::Unrecognized) return out;  // refused before label/address are read
  out.label = requireString(field(d, "label"), "label");
  const Json* address = field(d, "address");
  if (address == nullptr || address->is_null()) typeError("address is undefined");
  std::vector<std::string> required;
  switch (out.kind) {
    case SpawnDestinationKind::Subsidiary: required = {"subsidiaryId"}; break;
    case SpawnDestinationKind::Discord: required = {"guildId", "channelId"}; break;
    case SpawnDestinationKind::Slack: required = {"workspaceId", "channelId"}; break;
    default: break;
  }
  if (address->is_object()) {
    for (auto it = address->begin(); it != address->end(); ++it) {
      if (it.value().is_string()) {
        out.address.set(it.key(), it.value().get<std::string>());
      } else if (!it.value().is_null() && std::find(required.begin(), required.end(), it.key()) != required.end()) {
        typeError("address." + it.key() + ".trim is not a function");
      }
    }
  }
  return out;
}

RatingScale ratingScaleFrom(const Json& v) {
  RatingScale scale;
  scale.min = jsNumberOrNaN(field(v, "min"));
  scale.max = jsNumberOrNaN(field(v, "max"));
  for (const auto& item : requireArray(field(v, "items"), "items")) {
    if (item.is_null()) typeError("Cannot read properties of null (reading 'key')");
    scale.items.push_back(RatingItem{jsString(field(item, "key")), jsString(field(item, "label"))});
  }
  return scale;
}

BuildSettings buildFrom(const Json& v) {
  BuildSettings build;
  for (const auto& t : requireArray(field(v, "triggers"), "triggers")) {
    build.triggers.push_back(t.is_string() ? parseEnum<BuildTrigger>(t.get<std::string>()).value_or(BuildTrigger::Unrecognized)
                                           : BuildTrigger::Unrecognized);
  }
  for (const auto& p : requireArray(field(v, "platforms"), "platforms")) build.platforms.push_back(jsString(&p));
  return build;
}

DeploySettings deployFrom(const Json& v) {
  DeploySettings deploy;
  deploy.environments = stringArray(field(v, "environments"), "environments");
  deploy.managerRoles = stringArray(field(v, "managerRoles"), "managerRoles");
  return deploy;
}

WorkspaceSettingsInput settingsFrom(const std::string& code, const Json& body) {
  // Structural checks happen in planWorkspace; here we only reject non-object shapes.
  auto obj = [&](const char* key) -> const Json* {
    const Json* v = field(body, key);
    if (v != nullptr && !v->is_object() && !v->is_array()) throw BadRequestError(std::string(key) + " must be an object");
    if (v != nullptr && v->is_null()) throw BadRequestError(std::string(key) + " must be an object");
    return v;
  };
  const Json* name = field(body, "name");
  const Json* cc = field(body, "ccProjectCode");
  if (name == nullptr || !name->is_string() || cc == nullptr || !cc->is_string()) throw BadRequestError("name and ccProjectCode are required");
  const Json* naming = obj("branchNaming");
  const Json* scale = obj("ratingScale");
  const Json* build = obj("build");
  const Json* deploy = obj("deploy");
  WorkspaceSettingsInput input;
  input.projectCode = code;
  input.name = name->get<std::string>();
  input.ccProjectCode = cc->get<std::string>();
  // `if (input.branchNaming)` in planWorkspace: any object (arrays included) is truthy.
  if (naming) input.branchNaming = branchNamingFrom(*naming);
  const Json* destinations = field(body, "spawnDestinations");
  if (destinations != nullptr && destinations->is_array()) {
    for (const auto& d : *destinations) input.spawnDestinations.push_back(destinationFrom(d));
  }
  if (scale) input.ratingScale = ratingScaleFrom(*scale);
  if (build) input.build = buildFrom(*build);
  if (deploy) input.deploy = deployFrom(*deploy);
  const Json* debugIntake = field(body, "debugIntake");
  input.debugIntake = debugIntake != nullptr && debugIntake->is_boolean() && debugIntake->get<bool>();
  return input;
}

}  // namespace

void registerWorkspaceApi(Router& router, const AppDeps& deps) {
  router.add("PUT", "/api/projects/:code", [deps](const HttpRequest& req, const RouteParams& p) {
    return resultResponse(configureWorkspace(deps, settingsFrom(p.at("code"), readJson(req))));
  });
  router.add("POST", "/api/projects/:code/flow-status/refresh", [deps](const HttpRequest&, const RouteParams& p) {
    return resultResponse(refreshFlowObservation(deps, p.at("code")));
  });
  router.add("GET", "/api/projects/:code/overview", [deps](const HttpRequest& req, const RouteParams& p) {
    return resultResponse(evolution_streams::loadProjectOverview(deps, p.at("code"), req.query.get("variant")));
  }, {"variant"});
}

}  // namespace conflux::adapters::http
