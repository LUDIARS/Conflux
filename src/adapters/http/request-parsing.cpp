#include "adapters/http/request-parsing.hpp"

#include <algorithm>

#include "adapters/js-semantics.hpp"
#include "shared/text.hpp"

namespace conflux::adapters::http {

Json readJson(const HttpRequest& req) {
  const std::string& text = req.body.empty() ? std::string("{}") : req.body;
  Json value;
  // JSON.parse rejects a leading U+FEFF; nlohmann would silently skip it.
  if (text.rfind("\xEF\xBB\xBF", 0) == 0) throw BadRequestError("invalid JSON body");
  try {
    value = Json::parse(text);
  } catch (const Json::exception&) {
    throw BadRequestError("invalid JSON body");
  }
  if (!value.is_object()) throw BadRequestError("JSON object expected");
  return value;
}

UrlSearchParams readForm(const HttpRequest& req) { return UrlSearchParams(req.body); }

namespace {

const Json* member(const Json& source, const std::string& key) {
  if (!source.is_object()) return nullptr;
  auto it = source.find(key);
  return it == source.end() ? nullptr : &*it;
}

}  // namespace

std::string str(const Json& source, const std::string& key) {
  const Json* v = member(source, key);
  if (!v || !v->is_string()) throw BadRequestError(key + " must be a string");
  return v->get<std::string>();
}

std::optional<std::string> optStr(const Json& source, const std::string& key) {
  const Json* v = member(source, key);
  if (!v || v->is_null() || (v->is_string() && v->get_ref<const std::string&>().empty())) return std::nullopt;
  if (!v->is_string()) throw BadRequestError(key + " must be a string");
  return v->get<std::string>();
}

std::vector<std::string> strList(const Json& source, const std::string& key) {
  const Json* v = member(source, key);
  if (!v) return {};
  if (!v->is_array()) throw BadRequestError(key + " must be a string array");
  std::vector<std::string> out;
  for (const auto& x : *v) {
    if (!x.is_string()) throw BadRequestError(key + " must be a string array");
    out.push_back(x.get<std::string>());
  }
  return out;
}

std::optional<JsRecord<double>> numberRecord(const Json& source, const std::string& key) {
  const Json* v = member(source, key);
  if (!v) return std::nullopt;
  if (!v->is_object()) throw BadRequestError(key + " must be an object");
  // Object.entries order: array-index keys ascending first, then insertion order.
  JsRecord<Json> entries;
  for (const auto& [k, n] : v->items()) entries.set(k, n);
  JsRecord<double> out;
  for (const auto& [k, n] : entries) {
    if (!n.is_number()) throw BadRequestError(key + "." + k + " must be a number");
    out.set(k, n.get<double>());
  }
  return out;
}

std::string formValue(const UrlSearchParams& form, const std::string& key) { return form.get(key).value_or(""); }

std::vector<RuleLine> parseRuleLines(const std::string& text) {
  std::vector<RuleLine> out;
  std::size_t start = 0;
  while (start <= text.size()) {
    std::size_t end = text.find('\n', start);
    if (end == std::string::npos) end = text.size();
    std::string_view raw(text.data() + start, end - start);
    if (!raw.empty() && raw.back() == '\r' && end < text.size()) raw.remove_suffix(1);  // split(/\r?\n/)
    const std::string line = jsTrim(raw);
    if (!line.empty()) {
      const std::size_t i = line.find(':');
      if (i == std::string::npos) out.push_back({line, ""});
      else out.push_back({jsTrim(std::string_view(line).substr(0, i)), jsTrim(std::string_view(line).substr(i + 1))});
    }
    start = end + 1;
  }
  return out;
}

namespace {

/** JS `\s` for one header byte (node decodes header values as latin1). */
bool headerSpace(unsigned char c) { return (c >= 0x09 && c <= 0x0D) || c == 0x20 || c == 0xA0; }

}  // namespace

std::optional<std::string> bearerToken(const HttpRequest& req) {
  const auto header = req.header("authorization");
  if (!header || header->empty()) return std::nullopt;
  const std::string& h = *header;
  if (h.size() < 6 || toLowerAscii(h.substr(0, 6)) != "bearer") return std::nullopt;
  const std::string_view rest = std::string_view(h).substr(6);
  // `\s+` is greedy, `(.+)$` needs at least one character and no line terminator.
  std::size_t ws = 0;
  while (ws < rest.size() && headerSpace(static_cast<unsigned char>(rest[ws]))) ++ws;
  if (ws == 0) return std::nullopt;
  for (std::size_t j = std::min(ws, rest.size() - 1); j >= 1; --j) {
    const std::string_view token = rest.substr(j);
    if (token.find_first_of("\r\n") == std::string_view::npos) return std::string(token);
  }
  return std::nullopt;
}

}  // namespace conflux::adapters::http
