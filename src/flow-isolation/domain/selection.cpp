#include "flow-isolation/domain/selection.hpp"
#include "augur/contract_runtime.hpp" /* augur-inject:import:6501895b */
#include "../../../contracts/assess-checkout.contract.hpp" /* augur-inject:contract-predicate:1f276053 */

namespace conflux::flow_isolation {

using evolution_streams::MainlineBranch;
using evolution_streams::OtherBranch;
using evolution_streams::WorkBranch;

Result<FlowSelection> buildFlowSelection(const evolution_streams::BranchNamingPolicy& policy, const FlowSelectionInput& input) {
  auto work = evolution_streams::workBranchName(policy, input.tide, input.variant, input.task);
  if (!work) return work.failure();
  return FlowSelection{input.projectCode, input.tide, input.variant,
                       evolution_streams::mainlineBranchName(policy, input.tide, input.variant), work.value()};
}

CheckoutAssessment assessCheckout(const evolution_streams::BranchNamingPolicy& policy, const FlowSelection& selection,
                                  const Checkout& checkout) { return ::augur::invoke_observed(::augur::ContractSpec{"C-14", "3145b5fe", "src/flow-isolation/domain/selection.cpp:16"}, contracts::assess_checkout_checks, [&]() -> CheckoutAssessment { /* augur-inject:contract-wrap:3145b5fe */
  if (checkout.branch == selection.workBranch) {
    return {CheckoutVerdict::OnWorkBranch, false, "選択した流れの作業ブランチ上にいます"};
  }
  const auto parsed = evolution_streams::parseFlowBranch(policy, checkout.branch);
  std::string tide;
  std::string variant;
  if (const auto* m = std::get_if<MainlineBranch>(&parsed)) {
    tide = m->tide;
    variant = m->variant;
  } else if (const auto* w = std::get_if<WorkBranch>(&parsed)) {
    tide = w->tide;
    variant = w->variant;
  }
  const bool inFlow = !std::holds_alternative<OtherBranch>(parsed);
  const bool sameFlow = inFlow && tide == selection.tide && variant == selection.variant;
  if (checkout.branch == selection.baseBranch || (sameFlow && std::holds_alternative<MainlineBranch>(parsed))) {
    return {CheckoutVerdict::OnBaseBranch, !checkout.dirty,
            checkout.dirty ? "本流ブランチに未コミット変更があります。作業ブランチへ移る前に保存状態を確認してください"
                           : "本流ブランチ上です。作業ブランチへ切り替えます"};
  }
  if (inFlow) {
    return {CheckoutVerdict::OtherFlow, !checkout.dirty,
            checkout.dirty ? "別の流れ (" + tide + "/" + variant + ") に未コミット変更があります。別潮流へ持ち越さないため切り替えません"
                           : "別の流れ (" + tide + "/" + variant + ") にいます。選択した流れの作業ブランチへ切り替えます"};
  }
  return {CheckoutVerdict::OutsideFlow, !checkout.dirty,
          checkout.dirty ? "流れ外のブランチに未コミット変更があります。切り替えずに保存状態を保ちます"
                         : "流れ外のブランチです。選択した流れの作業ブランチへ切り替えます"};
}, policy, selection, checkout); /* augur-inject:contract-end:3145b5fe */ }

void to_json(Json& j, const FlowSelection& v) {
  j = Json::object();
  j["projectCode"] = v.projectCode;
  j["tide"] = v.tide;
  j["variant"] = v.variant;
  j["baseBranch"] = v.baseBranch;
  j["workBranch"] = v.workBranch;
}
void from_json(const Json& j, FlowSelection& v) {
  getReq(j, "projectCode", v.projectCode);
  getReq(j, "tide", v.tide);
  getReq(j, "variant", v.variant);
  getReq(j, "baseBranch", v.baseBranch);
  getReq(j, "workBranch", v.workBranch);
}

void to_json(Json& j, const CheckoutAssessment& v) {
  j = Json::object();
  j["verdict"] = v.verdict;
  j["canSwitch"] = v.canSwitch;
  j["message"] = v.message;
}

}  // namespace conflux::flow_isolation
