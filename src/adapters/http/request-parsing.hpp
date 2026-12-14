#pragma once
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "adapters/http/http-types.hpp"
#include "shared/js-record.hpp"
#include "shared/json.hpp"

namespace conflux::adapters::http {

/** Thrown by the readers below; the Router turns it into 400 {error: bad_request, message}. */
class BadRequestError : public std::runtime_error {
 public:
  using std::runtime_error::runtime_error;
};

/** JSON.parse(req.body || '{}'), which must be a (non-array) object. */
Json readJson(const HttpRequest& req);

/** `new URLSearchParams(req.body)`. */
UrlSearchParams readForm(const HttpRequest& req);

/** source[key] must be a string. */
std::string str(const Json& source, const std::string& key);

/** undefined / null / '' → nullopt; otherwise must be a string. */
std::optional<std::string> optStr(const Json& source, const std::string& key);

/** undefined → []; otherwise must be an array of strings. */
std::vector<std::string> strList(const Json& source, const std::string& key);

/** undefined → nullopt; otherwise an object whose values are all numbers (JS property order). */
std::optional<JsRecord<double>> numberRecord(const Json& source, const std::string& key);

/** form.get(key) ?? ''. */
std::string formValue(const UrlSearchParams& form, const std::string& key);

struct RuleLine {
  std::string key;
  std::string text;
};

/** Lines of "key: text" become rule entries (used by the HTML forms). */
std::vector<RuleLine> parseRuleLines(const std::string& text);

/** `/^Bearer\s+(.+)$/i` on the authorization header. */
std::optional<std::string> bearerToken(const HttpRequest& req);

}  // namespace conflux::adapters::http
