#include "cc-management-feed/domain/outcome-signals.hpp"

#include <stdexcept>

#include "cc-management-feed/domain/signal-rules.hpp"
#include "augur/contract_runtime.hpp" /* augur-inject:import:14b909b1 */
#include "../../../contracts/adoption-signal.contract.hpp" /* augur-inject:contract-predicate:15093c0a */
#include "../../../contracts/build-signal.contract.hpp" /* augur-inject:contract-predicate:5cf5f4a8 */
#include "../../../contracts/playtest-signal.contract.hpp" /* augur-inject:contract-predicate:49578a04 */
#include "../../../contracts/tide-closed-signal.contract.hpp" /* augur-inject:contract-predicate:24ca631b */

namespace conflux::cc_management_feed {

ManagementSignal adoptionSignal(const adoption_decisions::AdoptionDecision& decision) { return ::augur::invoke_observed(::augur::ContractSpec{"C-19", "c65d8ccf", "src/cc-management-feed/domain/outcome-signals.cpp:9"}, contracts::adoption_signal_checks, [&]() -> ManagementSignal { /* augur-inject:contract-wrap:c65d8ccf */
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
}, decision); /* augur-inject:contract-end:c65d8ccf */ }

std::optional<ManagementSignal> buildSignal(const playable_results::Build& build) { return ::augur::invoke_observed(::augur::ContractSpec{"C-20", "32d23489", "src/cc-management-feed/domain/outcome-signals.cpp:23"}, contracts::build_signal_checks, [&]() -> std::optional<ManagementSignal> { /* augur-inject:contract-wrap:32d23489 */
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
}, build); /* augur-inject:contract-end:32d23489 */ }

ManagementSignal playtestSignal(const playable_results::PlaytestResult& result) { return ::augur::invoke_observed(::augur::ContractSpec{"C-21", "6430dcfb", "src/cc-management-feed/domain/outcome-signals.cpp:40"}, contracts::playtest_signal_checks, [&]() -> ManagementSignal { /* augur-inject:contract-wrap:6430dcfb */
  ManagementSignal s;
  s.eventKey = "cf:playtest:" + result.id;
  s.kind = SignalKind::Playtest;
  s.projectCode = result.projectCode;
  s.targetKey = variantTarget(result.variantId);
  s.origin = result.origin;
  s.summary = clip(result.buildId + " (" + result.commit + "): " + result.summary);
  s.observedAt = result.observedAt;
  return s;
}, result); /* augur-inject:contract-end:6430dcfb */ }

ManagementSignal tideClosedSignal(const evolution_streams::Tide& tide) { return ::augur::invoke_observed(::augur::ContractSpec{"C-26", "29aa7c1a", "src/cc-management-feed/domain/outcome-signals.cpp:52"}, contracts::tide_closed_signal_checks, [&]() -> ManagementSignal { /* augur-inject:contract-wrap:29aa7c1a */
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
}, tide); /* augur-inject:contract-end:29aa7c1a */ }

}  // namespace conflux::cc_management_feed
