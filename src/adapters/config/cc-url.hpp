#pragma once
#include <functional>
#include <map>
#include <stdexcept>
#include <string>

namespace conflux::adapters::config {

/** Process environment as name → value. A missing key is `undefined`; main builds it from the real environment. */
using Env = std::map<std::string, std::string, std::less<>>;

class CcUrlError : public std::runtime_error {
 public:
  using std::runtime_error::runtime_error;
};

/**
 * Concordia base URL. An explicit `CONFLUX_CC_URL` wins; otherwise the `CONCORDIA_URL`
 * that Excubitor injects from Concordia's own catalog (`provides`) is used, so the Cc
 * address is never duplicated in Conflux's catalog. Neither set is a startup error.
 * Trailing slashes are removed. (C-16)
 */
std::string resolveCcBaseUrl(const Env& env);

}  // namespace conflux::adapters::config
