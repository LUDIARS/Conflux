#pragma once
#include <map>
#include <optional>
#include <string>

#include "augur/contract_runtime.hpp"
#include "contracts/contract-support.hpp"
#include "evolution-streams/domain/flow-rules.hpp"

/** C-2: a change whose `before` differs from the variant's current rule is rejected. */
namespace contracts {
inline const auto apply_rule_changes_checks = augur::post_only(
    [](const conflux::Result<std::vector<conflux::evolution_streams::RuleEntry>>& result,
       const std::vector<conflux::evolution_streams::RuleEntry>& rules,
       const std::vector<conflux::evolution_streams::RuleChange>& changes) -> augur::Verdict {
      std::map<std::string, std::string> current;
      for (const auto& r : rules) current[r.key] = r.text;  // new Map(...): the last entry for a key wins
      bool stale = false;
      for (const auto& c : changes) {
        const auto found = current.find(c.key);
        const std::optional<std::string> now = found == current.end() ? std::nullopt : std::optional<std::string>(found->second);
        stale = stale || now != c.before;
      }
      return support::holds(!stale || !result.ok(), "stale rule change applied");
    });
}  // namespace contracts
