#include "adapters/config/web-access.hpp"

#include <string_view>

#include "adapters/http/url-host.hpp"
#include "adapters/js-semantics.hpp"
#include "shared/text.hpp"

namespace conflux::adapters::config {

namespace {

std::vector<std::string> splitTrimmed(const std::optional<std::string>& value) {
  std::vector<std::string> out;
  const std::string text = value.value_or("");
  std::size_t start = 0;
  while (start <= text.size()) {
    std::size_t end = text.find(',', start);
    if (end == std::string::npos) end = text.size();
    std::string entry = jsTrim(std::string_view(text).substr(start, end - start));
    if (!entry.empty()) out.push_back(std::move(entry));
    start = end + 1;
  }
  return out;
}

/** String#toLowerCase for what can pass LABEL afterwards: ASCII, plus KELVIN SIGN (U+212A) → 'k'. */
std::string lowerForLabel(const std::string& text) {
  std::string out;
  std::size_t i = 0;
  while (i < text.size()) {
    const std::size_t from = i;
    const char32_t cp = nextCodePoint(text, i);
    if (cp == 0x212A) out.push_back('k');
    else if (cp >= 'A' && cp <= 'Z') out.push_back(static_cast<char>(cp - 'A' + 'a'));
    else out.append(text, from, i - from);
  }
  return out;
}

/** /^[a-z0-9](?:[a-z0-9-]{0,61}[a-z0-9])?$/ */
bool isLabel(std::string_view label) {
  if (label.empty() || label.size() > 63) return false;
  auto alnum = [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'); };
  if (!alnum(label.front()) || !alnum(label.back())) return false;
  for (char c : label) {
    if (!alnum(c) && c != '-') return false;
  }
  return true;
}

enum class OriginCheck { Exact, NotExact, Invalid };

/** `new URL(entry)` then `url.origin === entry && protocol is http(s)`. */
OriginCheck checkOrigin(const std::string& raw) {
  std::string entry;
  for (char c : raw) {
    if (c != '\t' && c != '\n' && c != '\r') entry.push_back(c);
  }
  while (!entry.empty() && static_cast<unsigned char>(entry.front()) <= 0x20) entry.erase(entry.begin());
  while (!entry.empty() && static_cast<unsigned char>(entry.back()) <= 0x20) entry.pop_back();
  // Scheme: ALPHA *( ALPHA / DIGIT / "+" / "-" / "." ) ":"
  std::size_t i = 0;
  auto alpha = [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); };
  if (entry.empty() || !alpha(entry[0])) return OriginCheck::Invalid;
  while (i < entry.size() && (alpha(entry[i]) || (entry[i] >= '0' && entry[i] <= '9') || entry[i] == '+' || entry[i] == '-' || entry[i] == '.')) ++i;
  if (i >= entry.size() || entry[i] != ':') return OriginCheck::Invalid;
  const std::string scheme = toLowerAscii(std::string_view(entry).substr(0, i));
  if (scheme != "http" && scheme != "https") return OriginCheck::NotExact;
  std::string_view rest = std::string_view(entry).substr(i + 1);
  while (!rest.empty() && (rest.front() == '/' || rest.front() == '\\')) rest.remove_prefix(1);
  const std::size_t end = rest.find_first_of("/\\?#");
  std::string_view authority = rest.substr(0, end);
  const std::size_t at = authority.rfind('@');
  if (at != std::string_view::npos) authority = authority.substr(at + 1);
  const auto parsed = http::parseHttpAuthority(authority);
  if (!parsed) return OriginCheck::Invalid;
  const int defaultPort = scheme == "http" ? 80 : 443;
  std::string origin = scheme + "://" + parsed->hostname;
  if (parsed->port && *parsed->port != defaultPort) origin += ":" + std::to_string(*parsed->port);
  return origin == raw ? OriginCheck::Exact : OriginCheck::NotExact;
}

}  // namespace

std::vector<std::string> parseAllowedHosts(const std::optional<std::string>& value) {
  std::vector<std::string> out;
  for (const auto& trimmedEntry : splitTrimmed(value)) {
    const std::string entry = lowerForLabel(trimmedEntry);
    if (entry.empty()) continue;
    const std::string_view hostname = entry.front() == '.' ? std::string_view(entry).substr(1) : std::string_view(entry);
    bool ok = utf16Length(hostname) <= 253;
    std::size_t start = 0;
    while (ok) {
      const std::size_t dot = hostname.find('.', start);
      ok = isLabel(hostname.substr(start, dot == std::string_view::npos ? std::string_view::npos : dot - start));
      if (dot == std::string_view::npos) break;
      start = dot + 1;
    }
    if (!ok) throw WebAccessError("LUDIARS_ALLOWED_HOSTS contains an invalid hostname");
    out.push_back(entry);
  }
  return out;
}

std::vector<std::string> parseOrigins(const std::string& key, const std::optional<std::string>& value) {
  std::vector<std::string> out;
  for (const auto& entry : splitTrimmed(value)) {
    switch (checkOrigin(entry)) {
      case OriginCheck::Invalid:
        throw WebAccessError(key + " contains an invalid origin");
      case OriginCheck::NotExact:
        throw WebAccessError(key + " entries must be exact http(s) origins");
      case OriginCheck::Exact:
        out.push_back(entry);
        break;
    }
  }
  return out;
}

WebAccess buildWebAccess(int port, const std::optional<std::string>& allowedHosts, const std::optional<std::string>& viewerOrigins) {
  WebAccess access;
  for (const char* host : {"127.0.0.1", "localhost", "[::1]"}) {
    const std::string authority = std::string(host) + ":" + std::to_string(port);
    access.hosts.insert(authority);
    access.origins.insert("http://" + authority);
  }
  for (auto& h : parseAllowedHosts(allowedHosts)) access.hosts.insert(std::move(h));
  for (auto& o : parseOrigins("CONFLUX_VIEWER_ORIGINS", viewerOrigins)) access.origins.insert(std::move(o));
  return access;
}

}  // namespace conflux::adapters::config
