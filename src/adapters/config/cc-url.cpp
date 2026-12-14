#include "adapters/config/cc-url.hpp"

#include "adapters/js-semantics.hpp"
#include "shared/text.hpp"
#include "augur/contract_runtime.hpp" /* augur-inject:import:6f9666a5 */
#include "../../../contracts/resolve-cc-base-url.contract.hpp" /* augur-inject:contract-predicate:c7fd1384 */

namespace conflux::adapters::config {

namespace {

std::string trimmed(const Env& env, const char* key) {
  auto it = env.find(key);
  return it == env.end() ? std::string() : jsTrim(it->second);
}

/** /^https?:\/\/[^/\s]+/ */
bool looksLikeHttpUrl(const std::string& value) {
  std::size_t at = 0;
  if (value.rfind("https://", 0) == 0) at = 8;
  else if (value.rfind("http://", 0) == 0) at = 7;
  else return false;
  if (at >= value.size() || value[at] == '/') return false;
  std::size_t i = at;
  return !isJsWhitespace(nextCodePoint(value, i));
}

}  // namespace

std::string resolveCcBaseUrl(const Env& env) { return ::augur::invoke_observed(::augur::ContractSpec{"C-16", "54cfd106", "src/adapters/config/cc-url.cpp:27"}, contracts::resolve_cc_base_url_checks, [&]() -> std::string { /* augur-inject:contract-wrap:54cfd106 */
  const std::string explicitUrl = trimmed(env, "CONFLUX_CC_URL");
  const std::string key = !explicitUrl.empty() ? "CONFLUX_CC_URL" : "CONCORDIA_URL";
  std::string value = !explicitUrl.empty() ? explicitUrl : trimmed(env, "CONCORDIA_URL");
  if (value.empty()) throw CcUrlError("CONFLUX_CC_URL or the Excubitor-injected CONCORDIA_URL is required");
  if (!looksLikeHttpUrl(value)) throw CcUrlError(key + " must be an http(s) URL");
  while (!value.empty() && value.back() == '/') value.pop_back();
  return value;
}, env); /* augur-inject:contract-end:54cfd106 */ }

}  // namespace conflux::adapters::config
