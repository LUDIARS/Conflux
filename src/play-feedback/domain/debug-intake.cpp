#include "play-feedback/domain/debug-intake.hpp"

namespace conflux::play_feedback {

Result<AdmittedDebugPost> admitDebugPost(const DebugPostInput& input) {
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
}

}  // namespace conflux::play_feedback
