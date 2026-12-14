#include "adoption-decisions/domain/decision-rules.hpp"

#include <algorithm>
#include <set>

#include "shared/text.hpp"
#include "augur/contract_runtime.hpp" /* augur-inject:import:8f9fbb5f */
#include "../../../contracts/plan-decision.contract.hpp" /* augur-inject:contract-predicate:3161a455 */
#include "../../../contracts/apply-integration-report.contract.hpp" /* augur-inject:contract-predicate:391ddf48 */

namespace conflux::adoption_decisions {

Result<AdoptionDecision> planDecision(const DecisionContext& ctx, const DecisionDraft& draft, const DecisionStamp& stamp) { return ::augur::invoke_observed(::augur::ContractSpec{"C-7", "79cf7bc6", "src/adoption-decisions/domain/decision-rules.cpp:10"}, contracts::plan_decision_checks, [&]() -> Result<AdoptionDecision> { /* augur-inject:contract-wrap:79cf7bc6 */
  if (ctx.variant.projectCode != draft.projectCode || ctx.variant.id != draft.variantId) {
    return fail("variant_not_found", "判断対象の亜流がこのプロジェクトにありません");
  }
  std::string reason = jsTrim(draft.reason);
  if (reason.empty()) return fail("missing_reason", "採用/見送りの理由を入力してください");
  std::string decidedBy = jsTrim(draft.decidedBy);
  if (decidedBy.empty()) return fail("missing_author", "判断者名を入力してください");

  const bool hasCommit = draft.commit && !draft.commit->empty();
  if (draft.verdict == Verdict::Adopted) {
    if (!hasCommit) return fail("missing_commit", "採用する版 (コミット) を指定してください");
    const auto& evidence = ctx.evidence;
    if (!evidence || evidence->commit != *draft.commit || evidence->artifactIds.empty()) {
      return fail("no_playable_artifact", "採用する版に試遊可能な成果物がありません。成果物のない結果は合流できません");
    }
  }
  const bool matching = ctx.evidence && draft.commit && ctx.evidence->commit == *draft.commit;
  AdoptionDecision d;
  d.id = stamp.id;
  d.projectCode = draft.projectCode;
  d.tideId = ctx.variant.tideId;
  d.variantId = ctx.variant.id;
  d.verdict = draft.verdict;
  if (hasCommit) d.target.commit = draft.commit;
  if (matching) {
    d.target.buildId = ctx.evidence->buildId;
    d.target.artifactIds = ctx.evidence->artifactIds;
  }
  d.reason = std::move(reason);
  d.decidedBy = std::move(decidedBy);
  d.relatedCommentIds = draft.relatedCommentIds;
  if (draft.ratingDigest && !draft.ratingDigest->empty()) d.ratingDigest = draft.ratingDigest;
  d.integration = draft.verdict == Verdict::Adopted ? IntegrationStatus{IntegrationAwaiting{}} : IntegrationStatus{IntegrationNotApplicable{}};
  d.decidedAt = stamp.at;
  return d;
}, ctx, draft, stamp); /* augur-inject:contract-end:79cf7bc6 */ }

Result<AdoptionDecision> applyIntegrationReport(const AdoptionDecision& decision, const IntegrationReport& report, const std::string& at) { return ::augur::invoke_observed(::augur::ContractSpec{"C-8", "a9308dda", "src/adoption-decisions/domain/decision-rules.cpp:48"}, contracts::apply_integration_report_checks, [&]() -> Result<AdoptionDecision> { /* augur-inject:contract-wrap:a9308dda */
  if (decision.verdict != Verdict::Adopted) return fail("not_adopted", "見送った判断に統合結果は記録できません");
  if (decision.target.commit != report.commit) return fail("commit_mismatch", "統合報告のコミットが採用した版と一致しません");
  if (std::holds_alternative<IntegrationIntegrated>(decision.integration)) return decision;
  AdoptionDecision next = decision;
  if (report.outcome == IntegrationOutcome::Integrated) {
    next.integration = IntegrationIntegrated{report.source, report.ref, at};
  } else {
    next.integration = IntegrationFailed{report.source, report.detail.value_or(report.ref), at};
  }
  return next;
}, decision, report, at); /* augur-inject:contract-end:a9308dda */ }

std::string describeIntegration(const IntegrationStatus& status) {
  if (std::holds_alternative<IntegrationNotApplicable>(status)) return "—";
  if (std::holds_alternative<IntegrationAwaiting>(status)) return "採用済み・コード未統合 (Rv/GitHub の統合報告待ち)";
  if (const auto* integrated = std::get_if<IntegrationIntegrated>(&status)) {
    return "統合済み (" + std::string(toString(integrated->source)) + ": " + integrated->ref + ")";
  }
  const auto& failed = std::get<IntegrationFailed>(status);
  return "統合失敗 (" + std::string(toString(failed.source)) + ": " + failed.detail + ")";
}

std::vector<AdoptionDecision> officialLineage(const std::vector<AdoptionDecision>& decisions) {
  std::set<std::string> manualVariants;
  for (const auto& d : decisions) {
    if (!d.automation) manualVariants.insert(d.variantId);
  }
  std::vector<AdoptionDecision> out;
  for (const auto& d : decisions) {
    if (d.verdict == Verdict::Adopted && (!d.automation || std::holds_alternative<IntegrationIntegrated>(d.integration) ||
                                          manualVariants.count(d.variantId) == 0)) {
      out.push_back(d);
    }
  }
  std::stable_sort(out.begin(), out.end(),
                   [](const AdoptionDecision& a, const AdoptionDecision& b) { return utf16Less(b.decidedAt, a.decidedAt); });
  return out;
}

}  // namespace conflux::adoption_decisions
