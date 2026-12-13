#include "cc-management-feed/domain/outcome-signals.hpp"

#include <stdexcept>

#include "cc-management-feed/domain/signal-rules.hpp"

namespace conflux::cc_management_feed {

ManagementSignal adoptionSignal(const adoption_decisions::AdoptionDecision& decision) {
  const std::string version =
      decision.target.commit && !decision.target.commit->empty() ? " (" + *decision.target.commit + ")" : std::string();
  ManagementSignal s;
  s.eventKey = "cf:adoption:" + decision.id;
  s.kind = SignalKind::Adoption;
  s.projectCode = decision.projectCode;
  s.targetKey = variantTarget(decision.variantId);
  s.origin = decision.origin.value_or(SignalOrigin::Human);
  s.summary = clip(std::string(toString(decision.verdict)) + " " + decision.reason + " (" + decision.decidedBy + ")" + version);
  s.observedAt = decision.decidedAt;
  return s;
}

std::optional<ManagementSignal> buildSignal(const playable_results::Build& build) {
  using playable_results::BuildState;
  if (build.state != BuildState::Succeeded && build.state != BuildState::Failed) return std::nullopt;
  const std::string detail = build.state == BuildState::Failed && build.failureSummary && !build.failureSummary->empty()
                                 ? ": " + *build.failureSummary
                                 : std::string();
  ManagementSignal s;
  s.eventKey = "cf:build:" + build.id;
  s.kind = SignalKind::Build;
  s.projectCode = build.projectCode;
  s.targetKey = variantTarget(build.variantId);
  s.origin = SignalOrigin::System;
  s.summary = clip(std::string(toString(build.state)) + " " + build.id + " (" + build.commit + ")" + detail);
  s.observedAt = build.updatedAt;
  return s;
}

ManagementSignal playtestSignal(const playable_results::PlaytestResult& result) {
  ManagementSignal s;
  s.eventKey = "cf:playtest:" + result.id;
  s.kind = SignalKind::Playtest;
  s.projectCode = result.projectCode;
  s.targetKey = variantTarget(result.variantId);
  s.origin = result.origin;
  s.summary = clip(result.buildId + " (" + result.commit + "): " + result.summary);
  s.observedAt = result.observedAt;
  return s;
}

ManagementSignal tideClosedSignal(const evolution_streams::Tide& tide) {
  if (!tide.closure) throw std::logic_error("tideClosedSignal: tide " + tide.id + " has no closure");
  const auto& closure = *tide.closure;
  ManagementSignal s;
  s.eventKey = "cf:tide-closed:" + tide.id;
  s.kind = SignalKind::TideClosed;
  s.projectCode = tide.projectCode;
  s.targetKey = tideTarget(tide.id);
  s.origin = closure.origin;
  s.summary = clip("潮流 " + tide.title + " (" + tide.slug + ") を閉じました: " + closure.reason + " (" + closure.closedBy + ")");
  s.observedAt = closure.closedAt;
  return s;
}

}  // namespace conflux::cc_management_feed
