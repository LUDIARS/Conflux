#pragma once
#include <string>
#include <variant>

#include "shared/json.hpp"
#include "shared/result.hpp"

namespace conflux::evolution_streams {

/**
 * How a variant's mainline is spelled in git (CF-DESIGN-001):
 * - 'suffix-main':          mainline = evolution/<tide>/<variant>/main
 * - 'variant-is-mainline':  mainline = evolution/<tide>/<variant> (shown as "main" in UI)
 * Git cannot hold both evolution/x/y and evolution/x/y/main, so this stays a per-project setting.
 * Settled on 2026-09-20 as 'suffix-main'.
 *
 * `Unrecognized` has no spelling: it stands for a value outside the union that arrived in an
 * unchecked request body (`parseEnum<MainlineNaming>(s).value_or(MainlineNaming::Unrecognized)`),
 * so validateBranchNamingPolicy can refuse it with the same code as the TypeScript version.
 */
enum class MainlineNaming { SuffixMain, VariantIsMainline, Unrecognized };

}  // namespace conflux::evolution_streams

CONFLUX_ENUM_STRINGS(conflux::evolution_streams::MainlineNaming,
                     {conflux::evolution_streams::MainlineNaming::SuffixMain, "suffix-main"},
                     {conflux::evolution_streams::MainlineNaming::VariantIsMainline, "variant-is-mainline"})

namespace conflux::evolution_streams {

struct BranchNamingPolicy {
  std::string evolutionPrefix;
  std::string workPrefix;
  MainlineNaming mainline = MainlineNaming::SuffixMain;
  bool operator==(const BranchNamingPolicy&) const = default;
};

struct MainlineBranch {
  std::string tide;
  std::string variant;
  bool operator==(const MainlineBranch&) const = default;
};
struct WorkBranch {
  std::string tide;
  std::string variant;
  std::string task;
  bool operator==(const WorkBranch&) const = default;
};
struct OtherBranch {
  bool operator==(const OtherBranch&) const = default;
};
/** `kind`: 'mainline' | 'work' | 'other'. */
using ParsedFlowBranch = std::variant<MainlineBranch, WorkBranch, OtherBranch>;

Result<BranchNamingPolicy> validateBranchNamingPolicy(const BranchNamingPolicy& policy);

std::string mainlineBranchName(const BranchNamingPolicy& policy, const std::string& tide, const std::string& variant);

Result<std::string> workBranchName(const BranchNamingPolicy& policy, const std::string& tide, const std::string& variant,
                                   const std::string& task);

ParsedFlowBranch parseFlowBranch(const BranchNamingPolicy& policy, const std::string& branch);

void to_json(Json& j, const BranchNamingPolicy& v);
void from_json(const Json& j, BranchNamingPolicy& v);
void to_json(Json& j, const MainlineBranch& v);
void to_json(Json& j, const WorkBranch& v);
void to_json(Json& j, const OtherBranch& v);
void to_json(Json& j, const ParsedFlowBranch& v);

}  // namespace conflux::evolution_streams
