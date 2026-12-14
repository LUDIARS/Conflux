#pragma once
#include <string>

#include "evolution-streams/domain/branch-naming.hpp"
#include "shared/json.hpp"
#include "shared/result.hpp"

namespace conflux::flow_isolation {

/**
 * The selection handed to Cc: `POST /v1/harness/conflux/select`
 * `{ session_id, selection: { projectCode, tide, variant, baseBranch, workBranch } }`.
 *
 * baseBranch is the variant's mainline under the project's naming policy, never the repository's
 * main (settled on 2026-09-26). Cf only hands the branch over; it never rebases or re-cuts history.
 */
struct FlowSelection {
  std::string projectCode;
  std::string tide;
  std::string variant;
  std::string baseBranch;
  std::string workBranch;
  bool operator==(const FlowSelection&) const = default;
};

struct FlowSelectionInput {
  std::string projectCode;
  std::string tide;
  std::string variant;
  std::string task;
};

Result<FlowSelection> buildFlowSelection(const evolution_streams::BranchNamingPolicy& policy, const FlowSelectionInput& input);

enum class CheckoutVerdict { OnWorkBranch, OnBaseBranch, OtherFlow, OutsideFlow };

}  // namespace conflux::flow_isolation

CONFLUX_ENUM_STRINGS(conflux::flow_isolation::CheckoutVerdict,
                     {conflux::flow_isolation::CheckoutVerdict::OnWorkBranch, "on-work-branch"},
                     {conflux::flow_isolation::CheckoutVerdict::OnBaseBranch, "on-base-branch"},
                     {conflux::flow_isolation::CheckoutVerdict::OtherFlow, "other-flow"},
                     {conflux::flow_isolation::CheckoutVerdict::OutsideFlow, "outside-flow"})

namespace conflux::flow_isolation {

struct CheckoutAssessment {
  CheckoutVerdict verdict = CheckoutVerdict::OutsideFlow;
  /** True only when moving is safe: no uncommitted changes would be carried into another flow. */
  bool canSwitch = false;
  std::string message;
};

struct Checkout {
  std::string branch;
  bool dirty = false;
};

/**
 * Cf-side pre-check of a checkout against the selected flow (CF-HARNESS-001). The actual
 * warning/switch is performed by the Cc hook; this mirrors its decision for display so a
 * user sees a mismatch before asking Cc to start work. Dirty trees are never moved.
 */
CheckoutAssessment assessCheckout(const evolution_streams::BranchNamingPolicy& policy, const FlowSelection& selection,
                                  const Checkout& checkout);

void to_json(Json& j, const FlowSelection& v);
void from_json(const Json& j, FlowSelection& v);
void to_json(Json& j, const CheckoutAssessment& v);

}  // namespace conflux::flow_isolation
