#pragma once
#include <optional>
#include <string>

#include "adapters/config/cc-url.hpp"
#include "augur/contract_runtime.hpp"
#include "shared/text.hpp"

/** C-16: an explicit CONFLUX_CC_URL wins; otherwise the Excubitor-injected CONCORDIA_URL is used. */
namespace contracts {
inline const auto resolve_cc_base_url_checks = augur::post_only(
    [](const std::string& url, const conflux::adapters::config::Env& env) -> augur::Verdict {
      // env[key]?.trim()
      const auto trimmed = [&](const char* key) -> std::optional<std::string> {
        const auto it = env.find(key);
        return it == env.end() ? std::nullopt : std::optional<std::string>(conflux::jsTrim(it->second));
      };
      const std::optional<std::string> explicitUrl = trimmed("CONFLUX_CC_URL");
      const bool hasExplicit = explicitUrl && !explicitUrl->empty();
      const std::optional<std::string> source = hasExplicit ? explicitUrl : trimmed("CONCORDIA_URL");
      if (!source || source->empty()) {
        return augur::fail("resolved a Cc URL although neither CONFLUX_CC_URL nor CONCORDIA_URL is set");
      }
      std::string stripped = *source;  // source.replace(/\/+$/, '')
      while (!stripped.empty() && stripped.back() == '/') stripped.pop_back();
      if (url != stripped) return augur::fail(hasExplicit ? "CONFLUX_CC_URL did not take precedence" : "CONCORDIA_URL was not used");
      if (url.rfind("http://", 0) != 0 && url.rfind("https://", 0) != 0) return augur::fail("resolved a non-http(s) Cc URL");
      return augur::pass();
    });
}  // namespace contracts
