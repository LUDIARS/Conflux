#pragma once
/**
 * Which Host / Origin values the Web entrance accepts (web-bootstrap convention, same
 * shape as Elegantia): the service's own loopback authorities, Excubitor's shared
 * `LUDIARS_ALLOWED_HOSTS` (leading dot = domain and subdomains), and an exact set of
 * extra Viewer origins. No public URL is derived here; Conflux has no tunnel.
 */
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

namespace conflux::adapters::config {

struct WebAccess {
  std::set<std::string> hosts;
  std::set<std::string> origins;
};

class WebAccessError : public std::runtime_error {
 public:
  using std::runtime_error::runtime_error;
};

/** Parses `LUDIARS_ALLOWED_HOSTS`; URLs, userinfo, ports-only and `*` are rejected. */
std::vector<std::string> parseAllowedHosts(const std::optional<std::string>& value);

/** Parses an exact, comma separated list of http(s) origins. */
std::vector<std::string> parseOrigins(const std::string& key, const std::optional<std::string>& value);

WebAccess buildWebAccess(int port, const std::optional<std::string>& allowedHosts, const std::optional<std::string>& viewerOrigins);

}  // namespace conflux::adapters::config
