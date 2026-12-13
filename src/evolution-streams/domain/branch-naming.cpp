#include "evolution-streams/domain/branch-naming.hpp"

#include <vector>

#include "evolution-streams/domain/slug.hpp"

namespace conflux::evolution_streams {

namespace {

/** /^[a-z][a-z0-9-]{0,30}$/ */
bool matchesPrefixPattern(const std::string& s) {
  if (s.empty() || s.size() > 31 || !(s[0] >= 'a' && s[0] <= 'z')) return false;
  for (std::size_t i = 1; i < s.size(); ++i) {
    const char c = s[i];
    if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-')) return false;
  }
  return true;
}

/** `branch.split('/')`. */
std::vector<std::string> splitSlash(const std::string& s) {
  std::vector<std::string> parts;
  std::size_t start = 0;
  for (;;) {
    const auto pos = s.find('/', start);
    if (pos == std::string::npos) {
      parts.push_back(s.substr(start));
      return parts;
    }
    parts.push_back(s.substr(start, pos - start));
    start = pos + 1;
  }
}

}  // namespace

Result<BranchNamingPolicy> validateBranchNamingPolicy(const BranchNamingPolicy& policy) {
  if (!matchesPrefixPattern(policy.evolutionPrefix) || !matchesPrefixPattern(policy.workPrefix)) {
    return fail("invalid_branch_prefix", "ブランチ接頭辞は英小文字で始まる英小文字・数字・ハイフンで指定してください");
  }
  if (policy.evolutionPrefix == policy.workPrefix) {
    return fail("invalid_branch_prefix", "本流と作業ブランチの接頭辞は別にしてください");
  }
  if (policy.mainline != MainlineNaming::SuffixMain && policy.mainline != MainlineNaming::VariantIsMainline) {
    return fail("invalid_mainline_naming", "本流の命名方式は suffix-main か variant-is-mainline を指定してください");
  }
  return policy;
}

std::string mainlineBranchName(const BranchNamingPolicy& policy, const std::string& tide, const std::string& variant) {
  std::string base = policy.evolutionPrefix + "/" + tide + "/" + variant;
  return policy.mainline == MainlineNaming::SuffixMain ? base + "/main" : base;
}

Result<std::string> workBranchName(const BranchNamingPolicy& policy, const std::string& tide, const std::string& variant,
                                   const std::string& task) {
  auto checked = validateSlug("作業名", task);
  if (!checked) return checked.failure();
  return policy.workPrefix + "/" + tide + "/" + variant + "/" + task;
}

ParsedFlowBranch parseFlowBranch(const BranchNamingPolicy& policy, const std::string& branch) {
  const auto parts = splitSlash(branch);
  if (parts[0] == policy.evolutionPrefix) {
    const bool suffixMain = policy.mainline == MainlineNaming::SuffixMain && parts.size() == 4 && parts[3] == "main";
    const bool bare = policy.mainline == MainlineNaming::VariantIsMainline && parts.size() == 3;
    if ((suffixMain || bare) && !parts[1].empty() && !parts[2].empty()) {
      return MainlineBranch{parts[1], parts[2]};
    }
    return OtherBranch{};
  }
  if (parts[0] == policy.workPrefix && parts.size() == 4 && !parts[1].empty() && !parts[2].empty() && !parts[3].empty()) {
    return WorkBranch{parts[1], parts[2], parts[3]};
  }
  return OtherBranch{};
}

void to_json(Json& j, const BranchNamingPolicy& v) {
  j = Json::object();
  j["evolutionPrefix"] = v.evolutionPrefix;
  j["workPrefix"] = v.workPrefix;
  j["mainline"] = v.mainline;
}
void from_json(const Json& j, BranchNamingPolicy& v) {
  getReq(j, "evolutionPrefix", v.evolutionPrefix);
  getReq(j, "workPrefix", v.workPrefix);
  getReq(j, "mainline", v.mainline);
}

void to_json(Json& j, const MainlineBranch& v) {
  j = Json{{"kind", "mainline"}, {"tide", v.tide}, {"variant", v.variant}};
}
void to_json(Json& j, const WorkBranch& v) {
  j = Json{{"kind", "work"}, {"tide", v.tide}, {"variant", v.variant}, {"task", v.task}};
}
void to_json(Json& j, const OtherBranch&) { j = Json{{"kind", "other"}}; }
void to_json(Json& j, const ParsedFlowBranch& v) {
  std::visit([&](const auto& alt) { to_json(j, alt); }, v);
}

}  // namespace conflux::evolution_streams
