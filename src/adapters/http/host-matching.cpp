#include "adapters/http/host-matching.hpp"

#include <string_view>

#include "adapters/http/url-host.hpp"
#include "adapters/js-semantics.hpp"

namespace conflux::adapters::http {

namespace {

/** /[\s,/@\\?#%]/ over a latin1 header value. */
bool hasRefusedChar(const std::string& host) {
  for (char ch : host) {
    const auto c = static_cast<unsigned char>(ch);
    if ((c >= 0x09 && c <= 0x0D) || c == 0x20 || c == 0xA0 || c == ',' || c == '/' || c == '@' || c == '\\' || c == '?' || c == '#' || c == '%') {
      return true;
    }
  }
  return false;
}

bool endsWith(std::string_view s, std::string_view suffix) {
  return s.size() >= suffix.size() && s.substr(s.size() - suffix.size()) == suffix;
}

}  // namespace

bool matchesHost(const std::optional<std::string>& host, const std::set<std::string>& allowed) {
  if (!host || host->empty() || hasRefusedChar(*host)) return false;
  // `new URL('http://' + host)`: trailing C0 controls are trimmed before parsing.
  std::string_view input = *host;
  while (!input.empty() && static_cast<unsigned char>(input.back()) <= 0x20) input.remove_suffix(1);
  const auto url = parseHttpAuthority(input);
  if (!url) return false;
  const std::string authority = toLowerAscii(*host);
  for (const auto& entry : allowed) {
    if (!entry.empty() && entry.front() == '.') {
      if (url->hostname == std::string_view(entry).substr(1) || endsWith(url->hostname, entry)) return true;
    } else if (authority == entry || (entry.find(':') == std::string::npos && url->hostname == entry)) {
      return true;
    }
  }
  return false;
}

}  // namespace conflux::adapters::http
