#include "play-feedback/domain/debug-intake.hpp"
#include "augur/contract_runtime.hpp" /* augur-inject:import:04be8fda */
#include "../../../contracts/admit-debug-post.contract.hpp" /* augur-inject:contract-predicate:c9d8c77e */

namespace conflux::play_feedback {

Result<AdmittedDebugPost> admitDebugPost(const DebugPostInput& input) { return ::augur::invoke_observed(::augur::ContractSpec{"C-5", "610e9115", "src/play-feedback/domain/debug-intake.cpp:5"}, contracts::admit_debug_post_checks, [&]() -> Result<AdmittedDebugPost> { /* augur-inject:contract-wrap:610e9115 */
  if (!input.intakeOpen) {
    return fail("conflux_flow_not_enabled",
                "このプロジェクトは Cf Flow のデバッグ投稿が有効ではありません (Cc の conflux_flow 未有効または未接続)");
  }
  const auto& variant = input.variant;
  if (!variant || variant->projectCode != input.claim.projectCode || variant->id != input.claim.variantId) {
    return fail("variant_not_found", "投稿元ビルドの亜流がこのプロジェクトにありません");
  }
  const bool sameBuild = input.build && input.build->id == input.claim.buildId;
  auto bound = bindPlayedBuild(*variant, sameBuild ? input.build : std::nullopt);
  if (!bound) return bound.failure();
  if (bound.value().commit != input.claim.commit) {
    return fail("build_mismatch", "投稿元ビルドのコミットが Cf の記録と一致しません");
  }
  return AdmittedDebugPost{*variant, bound.value()};
}, input); /* augur-inject:contract-end:610e9115 */ }

}  // namespace conflux::play_feedback
