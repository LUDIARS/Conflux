#include "adapters/http/api/hook-api.hpp"

#include <optional>
#include <stdexcept>
#include <vector>

#include "adapters/http/hook-auth.hpp"
#include "adapters/http/request-parsing.hpp"
#include "adapters/http/responses.hpp"
#include "adoption-decisions/application/decision-use-cases.hpp"
#include "playable-results/application/build-use-cases.hpp"
#include "playable-results/application/playtest-use-case.hpp"

namespace conflux::adapters::http {

namespace {

using playable_results::ArtifactDelivery;
using playable_results::ReportedArtifact;

std::optional<std::vector<ReportedArtifact>> artifacts(const Json& body) {
  auto it = body.find("artifacts");
  if (it == body.end()) return std::nullopt;
  if (!it->is_array()) throw BadRequestError("artifacts must be an array");
  std::vector<ReportedArtifact> out;
  for (const Json& a : *it) {
    // `a.sha256` on null is a TypeError in TS (500), not a bad request.
    if (a.is_null()) throw std::runtime_error("Cannot read properties of null (reading 'sha256')");
    ReportedArtifact artifact;
    artifact.sha256 = optStr(a, "sha256");
    if (a.is_object()) {
      auto size = a.find("sizeBytes");
      if (size != a.end()) {
        if (!size->is_number()) throw BadRequestError("sizeBytes must be a number");
        artifact.sizeBytes = size->get<double>();
      }
    }
    artifact.platform = str(a, "platform");
    // `str(a, 'delivery') as ArtifactDelivery`: an unknown value reaches the rules, which refuse it.
    artifact.delivery = parseEnum<ArtifactDelivery>(str(a, "delivery")).value_or(ArtifactDelivery::Unrecognized);
    artifact.uri = str(a, "uri");
    out.push_back(std::move(artifact));
  }
  return out;
}

}  // namespace

void registerHookApi(Router& router, const AppDeps& deps) {
  const HookAccess access{deps.hookToken, deps.mode};

  router.add("POST", "/api/hooks/build-events", [deps, access](const HttpRequest& req, const RouteParams&) {
    if (auto denied = checkHookToken(req, access)) return *denied;
    const Json b = readJson(req);
    const std::string state = str(b, "state");
    if (state != "running" && state != "succeeded" && state != "failed") throw BadRequestError("state must be running|succeeded|failed");
    auto seq = b.find("seq");
    if (seq == b.end() || !seq->is_number()) throw BadRequestError("seq must be a number");
    playable_results::BuildEvent event;
    event.logUri = optStr(b, "logUri");
    event.failureSummary = optStr(b, "failureSummary");
    event.artifacts = artifacts(b);
    event.dedupeKey = str(b, "dedupeKey");
    event.projectCode = str(b, "projectCode");
    event.variantId = str(b, "variantId");
    event.commit = str(b, "commit");
    event.seq = seq->get<double>();
    event.state = *parseEnum<playable_results::BuildState>(state);
    return resultResponse(playable_results::ingestBuildEvent(deps, event));
  });

  router.add("POST", "/api/hooks/playtest-results", [deps, access](const HttpRequest& req, const RouteParams&) {
    if (auto denied = checkHookToken(req, access)) return *denied;
    const Json b = readJson(req);
    const auto origin = parseEnum<evolution_streams::ProposalOrigin>(str(b, "origin"));
    if (!origin) throw BadRequestError("origin must be human|ai|system");
    const auto outcomeIt = b.find("outcome");
    const auto criticalIt = b.find("criticalBug");
    const bool hasOutcome = outcomeIt != b.end();
    const bool hasCritical = criticalIt != b.end();
    std::optional<playable_results::PlaytestOutcome> outcome;
    if (hasOutcome && outcomeIt->is_string()) outcome = parseEnum<playable_results::PlaytestOutcome>(outcomeIt->get<std::string>());
    if ((hasOutcome || hasCritical) && (!outcome || !hasCritical || !criticalIt->is_boolean())) {
      throw BadRequestError("outcome and criticalBug must be provided together as passed|failed and boolean");
    }
    playable_results::PlaytestResult input;
    input.id = str(b, "id");
    input.projectCode = str(b, "projectCode");
    input.variantId = str(b, "variantId");
    input.buildId = str(b, "buildId");
    input.commit = str(b, "commit");
    input.origin = *origin;
    input.summary = str(b, "summary");
    input.observedAt = str(b, "observedAt");
    if (hasOutcome) {
      input.outcome = outcome;
      input.criticalBug = criticalIt->get<bool>();
    }
    return resultResponse(playable_results::recordPlaytestResult(deps, input));
  });

  router.add("POST", "/api/hooks/integration", [deps, access](const HttpRequest& req, const RouteParams&) {
    if (auto denied = checkHookToken(req, access)) return *denied;
    const Json b = readJson(req);
    const auto source = parseEnum<adoption_decisions::IntegrationSource>(str(b, "source"));
    const auto outcome = parseEnum<adoption_decisions::IntegrationOutcome>(str(b, "outcome"));
    if (!source) throw BadRequestError("source must be cc|revisor|github");
    if (!outcome) throw BadRequestError("outcome must be integrated|failed");
    adoption_decisions::IntegrationInput input;
    input.detail = optStr(b, "detail");
    input.projectCode = str(b, "projectCode");
    input.decisionId = str(b, "decisionId");
    input.source = *source;
    input.commit = str(b, "commit");
    input.outcome = *outcome;
    input.ref = str(b, "ref");
    return resultResponse(adoption_decisions::recordIntegration(deps, input));
  });
}

}  // namespace conflux::adapters::http
