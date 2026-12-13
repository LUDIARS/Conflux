#pragma once
#include <optional>
#include <set>
#include <string>

namespace conflux::adapters::http {

/**
 * Host match: exact `host:port`, a bare hostname on any port, or a leading-dot entry for
 * the domain and its subdomains (`.example.test` never matches `badexample.test`).
 * The hostname is what `new URL('http://' + host).hostname` gives (see url-host.hpp).
 */
bool matchesHost(const std::optional<std::string>& host, const std::set<std::string>& allowed);

}  // namespace conflux::adapters::http
