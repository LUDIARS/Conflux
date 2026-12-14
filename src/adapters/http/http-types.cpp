#include "adapters/http/http-types.hpp"

#include <array>

#include "adapters/js-semantics.hpp"

namespace conflux::adapters::http {

namespace {

bool isSingleDot(std::string_view s) { return s == "." || toLowerAscii(s) == "%2e"; }

bool isDoubleDot(std::string_view s) {
  const std::string l = toLowerAscii(s);
  return l == ".." || l == ".%2e" || l == "%2e." || l == "%2e%2e";
}

bool inPathEncodeSet(unsigned char c) {
  return c < 0x20 || c > 0x7E || c == ' ' || c == '"' || c == '#' || c == '<' || c == '>' || c == '?' || c == '`' || c == '{' || c == '}';
}

std::string encodeSegment(std::string_view s) {
  static constexpr char HEX[] = "0123456789ABCDEF";
  std::string out;
  for (char ch : s) {
    const auto c = static_cast<unsigned char>(ch);
    if (inPathEncodeSet(c)) {
      out.push_back('%');
      out.push_back(HEX[c >> 4]);
      out.push_back(HEX[c & 0x0F]);
    } else {
      out.push_back(ch);
    }
  }
  return out;
}

}  // namespace

RequestTarget parseRequestTarget(std::string_view raw) {
  // The URL parser trims C0 controls / spaces at both ends and drops tab and newlines anywhere.
  std::string input;
  for (char c : raw) {
    if (c != '\t' && c != '\n' && c != '\r') input.push_back(c);
  }
  while (!input.empty() && static_cast<unsigned char>(input.front()) <= 0x20) input.erase(input.begin());
  while (!input.empty() && static_cast<unsigned char>(input.back()) <= 0x20) input.pop_back();

  std::string_view rest = input;
  const std::string lower = toLowerAscii(input.substr(0, 8));
  for (std::string_view scheme : {std::string_view("http:"), std::string_view("https:")}) {
    if (lower.rfind(scheme, 0) == 0) {
      rest.remove_prefix(scheme.size());
      std::size_t slashes = 0;
      while (slashes < rest.size() && (rest[slashes] == '/' || rest[slashes] == '\\')) ++slashes;
      rest.remove_prefix(slashes);
      const std::size_t end = rest.find_first_of("/\\?#");
      rest.remove_prefix(end == std::string_view::npos ? rest.size() : end);
      break;
    }
  }
  const std::size_t hash = rest.find('#');
  if (hash != std::string_view::npos) rest = rest.substr(0, hash);
  std::string_view pathPart = rest;
  std::string_view queryPart;
  const std::size_t q = rest.find('?');
  if (q != std::string_view::npos) {
    pathPart = rest.substr(0, q);
    queryPart = rest.substr(q + 1);
  }

  // Path state: segments separated by '/' or '\\'; relative input resolves against "/".
  std::vector<std::string> segments;
  std::string_view p = pathPart;
  if (!p.empty() && (p.front() == '/' || p.front() == '\\')) p.remove_prefix(1);
  std::size_t start = 0;
  while (true) {
    std::size_t end = start;
    while (end < p.size() && p[end] != '/' && p[end] != '\\') ++end;
    const std::string_view seg = p.substr(start, end - start);
    const bool last = end >= p.size();
    if (isDoubleDot(seg)) {
      if (!segments.empty()) segments.pop_back();
      if (last) segments.emplace_back();
    } else if (isSingleDot(seg)) {
      if (last) segments.emplace_back();
    } else {
      segments.push_back(encodeSegment(seg));
    }
    if (last) break;
    start = end + 1;
  }
  RequestTarget out;
  for (const auto& s : segments) out.path += "/" + s;
  if (out.path.empty()) out.path = "/";
  out.query = UrlSearchParams(queryPart);
  return out;
}

Headers mergeRequestHeaders(const std::vector<std::pair<std::string, std::string>>& raw) {
  static const std::array<std::string_view, 18> SINGLE{
      "age", "authorization", "content-length", "content-type", "etag", "expires", "from", "host", "if-modified-since",
      "if-unmodified-since", "last-modified", "location", "max-forwards", "proxy-authorization", "referer", "retry-after", "server", "user-agent",
  };
  Headers out;
  for (const auto& [name, value] : raw) {
    const std::string key = toLowerAscii(name);
    auto it = out.find(key);
    if (it == out.end()) {
      out.emplace(key, value);
      continue;
    }
    bool single = false;
    for (auto s : SINGLE) single = single || s == key;
    if (single) continue;
    it->second += (key == "cookie" ? "; " : ", ") + value;
  }
  return out;
}

}  // namespace conflux::adapters::http
