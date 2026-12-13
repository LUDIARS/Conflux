#include "adapters/cc/portus-cc-transport.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

#include "adapters/js-semantics.hpp"
#include "portus/net.hpp"
#include "portus/url.hpp"

namespace conflux::adapters::cc {

namespace {

using SteadyClock = std::chrono::steady_clock;

bool startsWith(std::string_view s, std::string_view prefix) { return s.substr(0, prefix.size()) == prefix; }

/** Maps a portus::FetchError (only its message is available) to the Node-style code CcHttpClient classifies. */
CcTransportError classify(const portus::FetchError& error, SteadyClock::time_point deadline) {
  const std::string_view what = error.what();
  // TS checks `controller.signal.aborted` first: past the deadline every failure is the timeout.
  if (what == "timeout" || SteadyClock::now() >= deadline) return CcTransportError::timeout();
  if (startsWith(what, "cannot resolve ")) return CcTransportError::connection("ENOTFOUND");
  if (startsWith(what, "cannot connect to ")) return CcTransportError::connection("ECONNREFUSED");
  if (startsWith(what, "tls: ")) return CcTransportError(std::string("ERR_TLS"), false, std::string(what));
  if (what == "response too large") return CcTransportError(std::string("ERR_RESPONSE_TOO_LARGE"), false, std::string(what));
  if (what == "invalid response" || what == "invalid chunk") return CcTransportError(std::string("EPROTO"), false, std::string(what));
  // "connection reset", "connection closed while sending", "connection closed before response", "response truncated"
  return CcTransportError(std::string("ECONNRESET"), false, std::string(what));
}

bool isRedirectStatus(int status) { return status == 301 || status == 302 || status == 303 || status == 307 || status == 308; }

void removeHeader(std::vector<std::pair<std::string, std::string>>& headers, std::string_view name) {
  headers.erase(std::remove_if(headers.begin(), headers.end(), [&](const auto& h) { return toLowerAscii(h.first) == name; }), headers.end());
}

std::optional<std::string> originOf(const std::string& url) {
  portus::Url parsed;
  if (!portus::parse_url(url, parsed)) return std::nullopt;
  return parsed.origin();
}

// ---- redirect target resolution ----

struct UrlParts {
  std::string scheme;     // lower case
  std::string authority;  // as given
  std::string path;       // starts with '/'
  std::optional<std::string> query;
};

bool isSingleDot(std::string_view s) { return s == "." || toLowerAscii(s) == "%2e"; }
bool isDoubleDot(std::string_view s) {
  const std::string l = toLowerAscii(s);
  return l == ".." || l == ".%2e" || l == "%2e." || l == "%2e%2e";
}

std::string removeDotSegments(std::string_view path) {
  std::vector<std::string> segments;
  std::vector<std::string> out;
  std::string_view rest = path.substr(path.empty() || path[0] != '/' ? 0 : 1);
  for (;;) {
    const std::size_t slash = rest.find('/');
    segments.emplace_back(rest.substr(0, slash));
    if (slash == std::string_view::npos) break;
    rest.remove_prefix(slash + 1);
  }
  for (std::size_t i = 0; i < segments.size(); ++i) {
    const bool last = i + 1 == segments.size();
    if (isSingleDot(segments[i])) {
      if (last) out.emplace_back();
    } else if (isDoubleDot(segments[i])) {
      if (!out.empty()) out.pop_back();
      if (last) out.emplace_back();
    } else {
      out.push_back(segments[i]);
    }
  }
  std::string joined = "/";
  for (std::size_t i = 0; i < out.size(); ++i) joined += (i ? "/" : "") + out[i];
  return joined;
}

/** Splits `rest` (after "scheme:") of an absolute http(s) URL that starts with "//". */
UrlParts splitHierarchical(std::string scheme, std::string_view rest) {
  UrlParts parts;
  parts.scheme = std::move(scheme);
  while (!rest.empty() && rest[0] == '/') rest.remove_prefix(1);  // special URLs ignore extra slashes
  const std::size_t authorityEnd = rest.find_first_of("/?#");
  parts.authority = toLowerAscii(rest.substr(0, authorityEnd));
  rest = authorityEnd == std::string_view::npos ? std::string_view() : rest.substr(authorityEnd);
  rest = rest.substr(0, rest.find('#'));
  const std::size_t q = rest.find('?');
  parts.path = std::string(rest.substr(0, q));
  if (q != std::string_view::npos) parts.query = std::string(rest.substr(q + 1));
  if (parts.path.empty()) parts.path = "/";
  return parts;
}

std::optional<UrlParts> parseAbsolute(std::string_view url) {
  const std::size_t colon = url.find("://");
  if (colon == std::string_view::npos) return std::nullopt;
  const std::string scheme = toLowerAscii(url.substr(0, colon));
  if (scheme != "http" && scheme != "https") return std::nullopt;
  return splitHierarchical(scheme, url.substr(colon + 1));
}

/** Bytes a request line / portus::parse_url cannot carry, as WHATWG would percent-encode them. */
std::string encodeUnsafe(std::string_view s, bool inQuery) {
  static const char* HEX = "0123456789ABCDEF";
  std::string out;
  for (const char ch : s) {
    const auto c = static_cast<unsigned char>(ch);
    const bool unsafe = c <= 0x20 || c >= 0x7F || c == '"' || c == '<' || c == '>' || (!inQuery && (c == '`' || c == '{' || c == '}')) ||
                        (inQuery && c == '\'');
    if (unsafe) {
      out += '%';
      out += HEX[c >> 4];
      out += HEX[c & 0xF];
    } else {
      out += ch;
    }
  }
  return out;
}

std::string serialize(const UrlParts& p) {
  std::string out = p.scheme + "://" + p.authority + encodeUnsafe(removeDotSegments(p.path), false);
  if (p.query) out += "?" + encodeUnsafe(*p.query, true);
  return out;
}

bool isSchemeStart(std::string_view s, std::size_t& colon) {
  if (s.empty() || !std::isalpha(static_cast<unsigned char>(s[0]))) return false;
  for (std::size_t i = 1; i < s.size(); ++i) {
    const auto c = static_cast<unsigned char>(s[i]);
    if (c == ':') {
      colon = i;
      return true;
    }
    if (!std::isalnum(c) && c != '+' && c != '-' && c != '.') return false;
  }
  return false;
}

}  // namespace

std::optional<std::string> resolveRedirectUrl(const std::string& base, const std::string& location) {
  const std::optional<UrlParts> b = parseAbsolute(base);
  if (!b) return std::nullopt;

  // URL parser pre-processing: trim C0 controls and spaces, drop tab / LF / CR, '\' is '/' for http(s).
  std::size_t first = 0;
  std::size_t last = location.size();
  while (first < last && static_cast<unsigned char>(location[first]) <= 0x20) ++first;
  while (last > first && static_cast<unsigned char>(location[last - 1]) <= 0x20) --last;
  std::string ref;
  for (std::size_t i = first; i < last; ++i) {
    const char c = location[i];
    if (c == '\t' || c == '\n' || c == '\r') continue;
    ref += c == '\\' ? '/' : c;
  }

  std::size_t colon = 0;
  if (isSchemeStart(ref, colon)) {
    const std::string scheme = toLowerAscii(std::string_view(ref).substr(0, colon));
    if (scheme != "http" && scheme != "https") return std::nullopt;
    const std::string_view rest = std::string_view(ref).substr(colon + 1);
    if (scheme != b->scheme || startsWith(rest, "//")) return serialize(splitHierarchical(scheme, rest));
    ref = std::string(rest);  // "http:foo" against an http base is relative
  }

  UrlParts out = *b;
  if (startsWith(ref, "//")) return serialize(splitHierarchical(b->scheme, ref));
  std::string_view r = std::string_view(ref).substr(0, ref.find('#'));
  if (r.empty()) return serialize(out);
  const std::size_t q = r.find('?');
  const std::string_view refPath = r.substr(0, q);
  const std::optional<std::string> refQuery = q == std::string_view::npos ? std::nullopt : std::optional<std::string>(std::string(r.substr(q + 1)));
  if (refPath.empty()) {
    out.query = refQuery;
    return serialize(out);
  }
  if (refPath[0] == '/') {
    out.path = std::string(refPath);
  } else {
    out.path = b->path.substr(0, b->path.rfind('/') + 1) + std::string(refPath);
  }
  out.query = refQuery;
  return serialize(out);
}

PortusCcTransport::PortusCcTransport(PortusCcTransportOptions options) : options_(std::move(options)) {}

TransportResponse PortusCcTransport::send(const TransportRequest& request) {
  const auto deadline = SteadyClock::now() + std::chrono::milliseconds(request.timeoutMs);
  std::string url = request.url;
  std::string method = request.method;
  std::vector<std::pair<std::string, std::string>> headers = request.headers;
  std::optional<std::string> body = request.body;

  for (int redirects = 0;; ++redirects) {
    const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - SteadyClock::now()).count();
    if (left <= 0) throw CcTransportError::timeout();

    portus::FetchRequest req;
    req.method = method;
    req.headers = headers;
    req.body = body.value_or("");
    req.timeout_ms = static_cast<int>(left);
    req.max_response_bytes = options_.maxResponseBytes;
    req.ca_file = options_.caFile;
    req.return_redirects = true;

    portus::FetchResponse res;
    try {
      res = portus::fetch(url, req);
    } catch (const portus::FetchError& error) {
      throw classify(error, deadline);
    }

    const std::string* location = res.headers.find("location");
    if (!isRedirectStatus(res.status) || !location) {
      // Portus does not read the body of any 3xx under return_redirects (300 / 305 / 306, or a
      // redirect status without Location): those come back with an empty body.
      return TransportResponse{res.status, std::move(res.body)};
    }

    if (redirects + 1 > options_.maxRedirects) throw std::runtime_error("redirect count exceeded");
    const std::optional<std::string> next = resolveRedirectUrl(url, *location);
    if (!next) throw std::runtime_error("invalid redirect location");

    if (((res.status == 301 || res.status == 302) && method == "POST") || (res.status == 303 && method != "GET" && method != "HEAD")) {
      method = "GET";
      body.reset();
      for (const char* name : {"content-encoding", "content-language", "content-location", "content-type"}) removeHeader(headers, name);
    }
    if (originOf(*next) != originOf(url)) {
      for (const char* name : {"authorization", "proxy-authorization", "cookie"}) removeHeader(headers, name);
    }
    url = *next;
  }
}

}  // namespace conflux::adapters::cc
