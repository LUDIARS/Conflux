#include "evolution-streams/domain/flow-rules.hpp"

#include <algorithm>
#include <set>
#include <utility>

#include "evolution-streams/domain/slug.hpp"
#include "shared/text.hpp"
#include "augur/contract_runtime.hpp" /* augur-inject:import:735fad04 */
#include "../../../contracts/plan-variant.contract.hpp" /* augur-inject:contract-predicate:ddb743e6 */
#include "../../../contracts/apply-rule-changes.contract.hpp" /* augur-inject:contract-predicate:fb687b74 */

namespace conflux::evolution_streams {

namespace {

Result<std::string> requireText(const std::string& label, const std::string& value) {
  std::string trimmed = jsTrim(value);
  if (!trimmed.empty()) return trimmed;
  return fail("missing_field", label + " を入力してください");
}

Result<std::vector<RuleEntry>> validateRules(const std::vector<RuleEntry>& rules) {
  std::set<std::string> keys;
  for (const auto& rule : rules) {
    if (jsTrim(rule.key).empty()) return fail("invalid_rule", "ルールのキーが空です");
    if (keys.count(rule.key) != 0) return fail("invalid_rule", "ルール " + rule.key + " が重複しています");
    keys.insert(rule.key);
  }
  return rules;
}

}  // namespace

Result<Tide> planTide(const std::vector<Tide>& existing, const TideDraft& draft, const Stamp& stamp) {
  auto slug = validateSlug("潮流", draft.slug);
  if (!slug) return slug.failure();
  auto title = requireText("潮流名", draft.title);
  if (!title) return title.failure();
  auto concept_ = requireText("潮流のコンセプト", draft.concept_);
  if (!concept_) return concept_.failure();
  if (std::any_of(existing.begin(), existing.end(),
                  [&](const Tide& t) { return t.projectCode == draft.projectCode && t.slug == draft.slug; })) {
    return fail("duplicate_tide", "潮流 " + draft.slug + " は既にあります");
  }
  Tide tide;
  tide.id = stamp.id;
  tide.projectCode = draft.projectCode;
  tide.slug = slug.value();
  tide.title = title.value();
  tide.concept_ = concept_.value();
  tide.status = TideStatus::Open;
  tide.createdAt = stamp.at;
  return tide;
}

Result<Variant> planVariant(const std::vector<Tide>& tides, const std::vector<Variant>& variants, const VariantDraft& draft,
                            const Stamp& stamp) { return ::augur::invoke_observed(::augur::ContractSpec{"C-1", "571064df", "src/evolution-streams/domain/flow-rules.cpp:54"}, contracts::plan_variant_checks, [&]() -> Result<Variant> { /* augur-inject:contract-wrap:571064df */
  const auto tide = std::find_if(tides.begin(), tides.end(), [&](const Tide& t) { return t.id == draft.tideId; });
  if (tide == tides.end() || tide->projectCode != draft.projectCode) {
    return fail("tide_not_found", "指定した潮流がこのプロジェクトにありません");
  }
  auto slug = validateSlug("亜流", draft.slug);
  if (!slug) return slug.failure();
  auto title = requireText("亜流名", draft.title);
  if (!title) return title.failure();
  auto concept_ = requireText("亜流のコンセプト", draft.concept_);
  if (!concept_) return concept_.failure();
  auto rules = validateRules(draft.rules);
  if (!rules) return rules.failure();
  if (std::any_of(variants.begin(), variants.end(), [&](const Variant& v) { return v.tideId == tide->id && v.slug == draft.slug; })) {
    return fail("duplicate_variant", "亜流 " + tide->slug + "/" + draft.slug + " は既にあります");
  }
  if (draft.branchedFrom) {
    const auto parent =
        std::find_if(variants.begin(), variants.end(), [&](const Variant& v) { return v.id == draft.branchedFrom->variantId; });
    if (parent == variants.end() || parent->projectCode != draft.projectCode) {
      return fail("parent_not_found", "分岐元の亜流がこのプロジェクトにありません");
    }
  }
  Variant variant;
  variant.id = stamp.id;
  variant.projectCode = draft.projectCode;
  variant.tideId = tide->id;
  variant.slug = slug.value();
  variant.title = title.value();
  variant.concept_ = concept_.value();
  variant.rules = rules.value();
  variant.branchedFrom = draft.branchedFrom;
  variant.createdAt = stamp.at;
  return variant;
}, tides, variants, draft, stamp); /* augur-inject:contract-end:571064df */ }

Result<std::vector<RuleEntry>> applyRuleChanges(const std::vector<RuleEntry>& rules, const std::vector<RuleChange>& changes) { return ::augur::invoke_observed(::augur::ContractSpec{"C-2", "816c3ced", "src/evolution-streams/domain/flow-rules.cpp:91"}, contracts::apply_rule_changes_checks, [&]() -> Result<std::vector<RuleEntry>> { /* augur-inject:contract-wrap:816c3ced */
  // `new Map(rules.map(r => [r.key, r.text]))`: insertion ordered, a repeated key keeps its first slot and last text.
  std::vector<std::pair<std::string, std::string>> next;
  auto find = [&](const std::string& key) {
    return std::find_if(next.begin(), next.end(), [&](const auto& e) { return e.first == key; });
  };
  for (const auto& r : rules) {
    auto it = find(r.key);
    if (it != next.end()) it->second = r.text;
    else next.emplace_back(r.key, r.text);
  }
  std::set<std::string> seen;
  for (const auto& change : changes) {
    if (seen.count(change.key) != 0) return fail("invalid_rule_change", "ルール " + change.key + " の変更が重複しています");
    seen.insert(change.key);
    auto it = find(change.key);
    const std::optional<std::string> current = it == next.end() ? std::nullopt : std::optional<std::string>(it->second);
    if (current != change.before) {
      return fail("rule_conflict", "ルール " + change.key + " の変更前の内容が現在の亜流と一致しません");
    }
    if (!change.before && !change.after) {
      return fail("invalid_rule_change", "ルール " + change.key + " の変更内容が空です");
    }
    if (!change.after) {
      next.erase(it);
    } else if (it != next.end()) {
      it->second = *change.after;
    } else {
      next.emplace_back(change.key, *change.after);
    }
  }
  std::vector<RuleEntry> out;
  out.reserve(next.size());
  for (auto& [key, text] : next) out.push_back(RuleEntry{key, text});
  return out;
}, rules, changes); /* augur-inject:contract-end:816c3ced */ }

Result<PlannedRevision> planRevision(const Variant& variant, const RevisionDraft& draft, const Stamp& stamp) {
  if (variant.projectCode != draft.projectCode || variant.id != draft.variantId) {
    return fail("variant_mismatch", "改修の対象亜流がこのプロジェクトの亜流と一致しません");
  }
  auto intent = requireText("改修意図", draft.intent);
  if (!intent) return intent.failure();
  auto branch = requireText("Git ブランチ", draft.gitRef.branch);
  if (!branch) return branch.failure();
  auto rules = applyRuleChanges(variant.rules, draft.ruleChanges);
  if (!rules) return rules.failure();
  const std::string commit = draft.gitRef.commit ? jsTrim(*draft.gitRef.commit) : std::string();
  PlannedRevision out;
  out.revision.id = stamp.id;
  out.revision.projectCode = variant.projectCode;
  out.revision.tideId = variant.tideId;
  out.revision.variantId = variant.id;
  out.revision.intent = intent.value();
  out.revision.summary = jsTrim(draft.summary);
  out.revision.ruleChanges = draft.ruleChanges;
  out.revision.gitRef.branch = branch.value();
  if (!commit.empty()) out.revision.gitRef.commit = commit;
  out.revision.createdAt = stamp.at;
  out.variant = variant;
  out.variant.rules = rules.value();
  return out;
}

std::optional<std::string> targetCommitOf(const std::vector<Revision>& revisions, const std::string& variantId) {
  std::vector<const Revision*> withCommit;
  for (const auto& r : revisions) {
    if (r.variantId == variantId && r.gitRef.commit && !r.gitRef.commit->empty()) withCommit.push_back(&r);
  }
  std::stable_sort(withCommit.begin(), withCommit.end(),
                   [](const Revision* a, const Revision* b) { return utf16Less(a->createdAt, b->createdAt); });
  if (withCommit.empty()) return std::nullopt;
  return withCommit.back()->gitRef.commit;
}

}  // namespace conflux::evolution_streams
