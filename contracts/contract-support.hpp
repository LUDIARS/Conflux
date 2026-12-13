#pragma once
/**
 * Helpers shared by the C++ predicate headers (`*.contract.hpp`). They reproduce the small
 * pieces of JavaScript the TypeScript predicates (`*.contract.ts`) relied on, so each C++
 * predicate makes the same checks and reports the same failure message.
 */
#include <string>
#include <string_view>
#include <vector>

#include "augur/contract_runtime.hpp"

namespace contracts::support {

/** `cond || 'reason'` in the TypeScript predicates. */
inline augur::Verdict holds(bool ok, const char* reason) { return ok ? augur::pass() : augur::fail(reason); }

/** `Array#join()` (comma separated). */
inline std::string join(const std::vector<std::string>& items) {
  std::string out;
  for (std::size_t i = 0; i < items.size(); ++i) {
    if (i > 0) out += ",";
    out += items[i];
  }
  return out;
}

inline bool startsWith(std::string_view text, std::string_view prefix) { return text.substr(0, prefix.size()) == prefix; }

}  // namespace contracts::support
