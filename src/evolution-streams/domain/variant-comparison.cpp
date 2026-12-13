#include "evolution-streams/domain/variant-comparison.hpp"

#include <algorithm>
#include <utility>

#include "shared/text.hpp"

namespace conflux::evolution_streams {

namespace {

/** `new Map(rules.map(r => [r.key, r.text]))` lookup: the last text of a key wins. */
std::optional<std::string> ruleText(const std::vector<RuleEntry>& rules, const std::string& key) {
  std::optional<std::string> out;
  for (const auto& r : rules) {
    if (r.key == key) out = r.text;
  }
  return out;
}

}  // namespace

VariantComparison compareVariants(const Variant& left, const Variant& right) {
  std::vector<std::string> keys;
  for (const auto* rules : {&left.rules, &right.rules}) {
    for (const auto& r : *rules) {
      if (std::find(keys.begin(), keys.end(), r.key) == keys.end()) keys.push_back(r.key);
    }
  }
  std::stable_sort(keys.begin(), keys.end(), [](const std::string& a, const std::string& b) { return utf16Less(a, b); });
  VariantComparison out{{left.id, left.title, left.concept_}, {right.id, right.title, right.concept_}, {}};
  for (const auto& key : keys) {
    const auto l = ruleText(left.rules, key);
    const auto r = ruleText(right.rules, key);
    if (!l) out.rules.push_back(RuleDiffRow{key, std::nullopt, r, RuleDiffState::OnlyRight});
    else if (!r) out.rules.push_back(RuleDiffRow{key, l, std::nullopt, RuleDiffState::OnlyLeft});
    else out.rules.push_back(RuleDiffRow{key, l, r, *l == *r ? RuleDiffState::Same : RuleDiffState::Differs});
  }
  return out;
}

void to_json(Json& j, const RuleDiffRow& v) {
  j = Json::object();
  j["key"] = v.key;
  putOpt(j, "left", v.left);
  putOpt(j, "right", v.right);
  j["state"] = v.state;
}
void to_json(Json& j, const VariantSide& v) {
  j = Json::object();
  j["id"] = v.id;
  j["title"] = v.title;
  j["concept"] = v.concept_;
}
void to_json(Json& j, const VariantComparison& v) {
  j = Json::object();
  j["left"] = v.left;
  j["right"] = v.right;
  j["rules"] = v.rules;
}

}  // namespace conflux::evolution_streams
