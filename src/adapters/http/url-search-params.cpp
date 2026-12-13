#include "adapters/http/url-search-params.hpp"

#include "adapters/js-semantics.hpp"

namespace conflux::adapters::http {

namespace {

int hexValue(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

/** Percent-decodes bytes; a '%' not followed by two hex digits stays literal. '+' is a space. */
std::string formDecode(std::string_view text) {
  std::string bytes;
  bytes.reserve(text.size());
  for (std::size_t i = 0; i < text.size(); ++i) {
    const char c = text[i];
    if (c == '+') {
      bytes.push_back(' ');
    } else if (c == '%' && i + 2 < text.size() && hexValue(text[i + 1]) >= 0 && hexValue(text[i + 2]) >= 0) {
      bytes.push_back(static_cast<char>(hexValue(text[i + 1]) * 16 + hexValue(text[i + 2])));
      i += 2;
    } else {
      bytes.push_back(c);
    }
  }
  return decodeUtf8Lossy(bytes);
}

}  // namespace

UrlSearchParams::UrlSearchParams(std::string_view text) {
  if (!text.empty() && text.front() == '?') text.remove_prefix(1);
  std::size_t start = 0;
  while (start <= text.size()) {
    std::size_t end = text.find('&', start);
    if (end == std::string_view::npos) end = text.size();
    const std::string_view seq = text.substr(start, end - start);
    if (!seq.empty()) {
      const std::size_t eq = seq.find('=');
      const std::string_view name = eq == std::string_view::npos ? seq : seq.substr(0, eq);
      const std::string_view value = eq == std::string_view::npos ? std::string_view() : seq.substr(eq + 1);
      list_.emplace_back(formDecode(name), formDecode(value));
    }
    start = end + 1;
  }
}

UrlSearchParams::UrlSearchParams(std::vector<std::pair<std::string, std::string>> pairs) {
  for (auto& [k, v] : pairs) list_.emplace_back(decodeUtf8Lossy(k), decodeUtf8Lossy(v));
}

std::optional<std::string> UrlSearchParams::get(std::string_view name) const {
  for (const auto& [k, v] : list_) {
    if (k == name) return v;
  }
  return std::nullopt;
}

std::vector<std::string> UrlSearchParams::getAll(std::string_view name) const {
  std::vector<std::string> out;
  for (const auto& [k, v] : list_) {
    if (k == name) out.push_back(v);
  }
  return out;
}

bool UrlSearchParams::has(std::string_view name) const { return get(name).has_value(); }

void UrlSearchParams::set(const std::string& name, const std::string& value) {
  const std::string n = decodeUtf8Lossy(name);
  bool found = false;
  std::vector<std::pair<std::string, std::string>> next;
  for (auto& entry : list_) {
    if (entry.first != n) {
      next.push_back(std::move(entry));
    } else if (!found) {
      found = true;
      next.emplace_back(n, decodeUtf8Lossy(value));
    }
  }
  if (!found) next.emplace_back(n, decodeUtf8Lossy(value));
  list_ = std::move(next);
}

void UrlSearchParams::append(const std::string& name, const std::string& value) {
  list_.emplace_back(decodeUtf8Lossy(name), decodeUtf8Lossy(value));
}

void UrlSearchParams::remove(std::string_view name) {
  std::erase_if(list_, [&](const auto& e) { return e.first == name; });
}

std::string formUrlEncode(std::string_view text) {
  static constexpr char HEX[] = "0123456789ABCDEF";
  std::string out;
  for (char ch : text) {
    const auto c = static_cast<unsigned char>(ch);
    if (c == ' ') {
      out.push_back('+');
    } else if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '*' || c == '-' || c == '.' || c == '_') {
      out.push_back(static_cast<char>(c));
    } else {
      out.push_back('%');
      out.push_back(HEX[c >> 4]);
      out.push_back(HEX[c & 0x0F]);
    }
  }
  return out;
}

std::string UrlSearchParams::toString() const {
  std::string out;
  for (const auto& [k, v] : list_) {
    if (!out.empty()) out.push_back('&');
    out += formUrlEncode(k);
    out.push_back('=');
    out += formUrlEncode(v);
  }
  return out;
}

}  // namespace conflux::adapters::http
