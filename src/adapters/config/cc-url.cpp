#include "adapters/config/cc-url.hpp"

#include "adapters/js-semantics.hpp"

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

std::string resolveCcBaseUrl(const Env& env) {
  const std::string explicitUrl = trimmed(env, "CONFLUX_CC_URL");
  const std::string key = !explicitUrl.empty() ? "CONFLUX_CC_URL" : "CONCORDIA_URL";
  std::string value = !explicitUrl.empty() ? explicitUrl : trimmed(env, "CONCORDIA_URL");
  if (value.empty()) throw CcUrlError("CONFLUX_CC_URL or the Excubitor-injected CONCORDIA_URL is required");
  if (!looksLikeHttpUrl(value)) throw CcUrlError(key + " must be an http(s) URL");
  while (!value.empty() && value.back() == '/') value.pop_back();
  return value;
}

}  // namespace conflux::adapters::config
