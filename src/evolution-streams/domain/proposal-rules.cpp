#include "evolution-streams/domain/proposal-rules.hpp"

#include <algorithm>

#include "evolution-streams/domain/slug.hpp"
#include "shared/text.hpp"
#include "augur/contract_runtime.hpp" /* augur-inject:import:c85614bf */
#include "../../../contracts/plan-proposal.contract.hpp" /* augur-inject:contract-predicate:b76084c1 */

namespace conflux::evolution_streams {

Result<ProposalPlan> planProposal(const ProposalInput& input) { return ::augur::invoke_observed(::augur::ContractSpec{"C-22", "5365c80a", "src/evolution-streams/domain/proposal-rules.cpp:10"}, contracts::plan_proposal_checks, [&]() -> Result<ProposalPlan> { /* augur-inject:contract-wrap:5365c80a */
  const ProposalDraft& draft = input.draft;
  const auto& tides = input.tides;
  const auto& variants = input.variants;
  const auto existing = std::find_if(variants.begin(), variants.end(),
                                     [&](const Variant& v) { return v.proposal && v.proposal->id == draft.proposalId; });
  if (existing != variants.end()) {
    const auto tide = std::find_if(tides.begin(), tides.end(), [&](const Tide& t) { return t.id == existing->tideId; });
    if (tide == tides.end()) return fail("tide_not_found", "提案の潮流が見つかりません");
    return ProposalPlan{ExistingProposal{*tide, *existing}};
  }
  if (input.activeCount >= input.limit) {
    return fail("variant_capacity_reached", "アクティブな亜流が上限（" + std::to_string(input.limit) + " 件）に達しました");
  }
  if (jsTrim(draft.proposalId).empty() || utf16Length(draft.proposalId) > 256 || utf16Length(draft.title) > 256 ||
      utf16Length(draft.summary) > 4000 || draft.evidence.size() > 32 ||
      std::any_of(draft.evidence.begin(), draft.evidence.end(),
                  [](const std::string& ref) { return jsTrim(ref).empty() || utf16Length(ref) > 512; })) {
    return fail("invalid_proposal", "提案 ID、タイトル、要約、根拠の長さを確認してください");
  }
  auto slug = validateSlug("対象潮流", draft.targetTide.value_or("proposals"));
  if (!slug) return slug.failure();
  const auto previous = std::find_if(tides.begin(), tides.end(), [&](const Tide& t) { return t.slug == slug.value(); });
  const bool hasPrevious = previous != tides.end();
  // A closed tide was judged to have no prospect; only replays of its earlier proposals are answered.
  if (hasPrevious && previous->status == TideStatus::Closed) {
    return fail("tide_closed", "潮流 " + previous->slug + " は閉じているため提案を受け付けません");
  }
  Result<Tide> tide = hasPrevious ? Result<Tide>(*previous)
                                  : planTide(tides,
                                             TideDraft{draft.projectCode, slug.value(), draft.targetTide.value_or("改善提案"),
                                                       "改善提案から作成した亜流を管理する潮流"},
                                             input.tideStamp);
  if (!tide) return tide.failure();
  auto variant = planVariant({tide.value()}, variants,
                             VariantDraft{draft.projectCode, tide.value().id, input.variantSlug, draft.title, draft.summary, {}, std::nullopt},
                             input.variantStamp);
  if (!variant) return variant.failure();
  CreatedProposal created;
  created.tide = tide.value();
  created.createTide = !hasPrevious;
  created.variant = variant.value();
  created.variant.proposal = VariantProposal{draft.proposalId, draft.origin, draft.evidence};
  return ProposalPlan{std::move(created)};
}, input); /* augur-inject:contract-end:5365c80a */ }

void to_json(Json& j, const ExistingProposal& v) {
  j = Json::object();
  j["kind"] = "existing";
  j["tide"] = v.tide;
  j["variant"] = v.variant;
}
void to_json(Json& j, const CreatedProposal& v) {
  j = Json::object();
  j["kind"] = "created";
  j["tide"] = v.tide;
  j["variant"] = v.variant;
  j["createTide"] = v.createTide;
}
void to_json(Json& j, const ProposalPlan& v) {
  std::visit([&](const auto& alt) { to_json(j, alt); }, v);
}

}  // namespace conflux::evolution_streams
