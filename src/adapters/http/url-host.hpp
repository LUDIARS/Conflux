#pragma once
/**
 * The parts of the WHATWG URL parser that host-matching (`new URL('http://' + host)`) and
 * web-access (`new URL(entry).origin`) relied on, for special (http/https) URLs: host-and-port
 * splitting, IPv4 forms (`0x7f.1` → `127.0.0.1`), IPv6 compression, lower-casing and forbidden
 * code points. No TS counterpart file (built into JS). Non-ASCII hosts are refused (see
 * parseHttpAuthority).
 */
#include <optional>
#include <string>
#include <string_view>

namespace conflux::adapters::http {

struct HttpAuthority {
  /** URL#hostname: canonical host (`[::1]` keeps its brackets). */
  std::string hostname;
  /** Explicit port, if any (an empty port after ':' is none). */
  std::optional<int> port;
};

/**
 * Parses the authority of `http://<authority>` (no userinfo, path, query or fragment).
 * nullopt is a parse failure. Any byte >= 0x80 is a failure: IDNA mapping is not implemented,
 * which can only refuse (never admit) a non-ASCII Host or origin.
 */
std::optional<HttpAuthority> parseHttpAuthority(std::string_view authority);

/** Host parser for special URLs (domain / IPv4 / [IPv6]); nullopt is failure. ASCII only. */
std::optional<std::string> parseSpecialHost(std::string_view input);

}  // namespace conflux::adapters::http
