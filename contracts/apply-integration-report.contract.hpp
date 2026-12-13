#pragma once
#include <string>
#include <variant>

#include "adoption-decisions/domain/decision-rules.hpp"
#include "augur/contract_runtime.hpp"
#include "contracts/contract-support.hpp"

/** C-8: "integrated" is reached only from an adopted decision and a matching integration report. */
namespace contracts {
inline const auto apply_integration_report_checks = augur::post_only(
    [](const conflux::Result<conflux::adoption_decisions::AdoptionDecision>& result,
       const conflux::adoption_decisions::AdoptionDecision& decision, const conflux::adoption_decisions::IntegrationReport& report,
       const std::string&) -> augur::Verdict {
      using namespace conflux::adoption_decisions;
      if (!result.ok() || !std::holds_alternative<IntegrationIntegrated>(result.value().integration)) return augur::pass();
      if (std::holds_alternative<IntegrationIntegrated>(decision.integration)) return augur::pass();
      return support::holds(decision.verdict == Verdict::Adopted && report.outcome == IntegrationOutcome::Integrated &&
                                std::optional<std::string>(report.commit) == decision.target.commit,
                            "integrated without report");
    });
}  // namespace contracts
