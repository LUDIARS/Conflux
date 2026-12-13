#pragma once
/** Transport-neutral request/response so routes can be exercised without opening a socket. */
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "adapters/http/url-search-params.hpp"

namespace conflux::adapters::http {

/** Header names are lower case. A missing key is JS `undefined`. */
using Headers = std::map<std::string, std::string>;

struct HttpRequest {
  std::string method;
  /** URL pathname (dot segments resolved, still percent-encoded), without the query. */
  std::string path;
  UrlSearchParams query;
  Headers headers;
  std::string body;
  /**
   * Peer address of the connection (e.g. `127.0.0.1`, `::1`, `::ffff:127.0.0.1`), when the
   * transport knows it. Absent means unknown and is never treated as loopback.
   */
  std::optional<std::string> remoteAddress;

  /** `headers[name]` (name must be lower case). */
  std::optional<std::string> header(const std::string& name) const {
    auto it = headers.find(name);
    if (it == headers.end()) return std::nullopt;
    return it->second;
  }
};

struct HttpResponse {
  int status = 200;
  Headers headers;
  std::string body;
};

using RouteParams = std::map<std::string, std::string>;

using RouteHandler = std::function<HttpResponse(const HttpRequest&, const RouteParams&)>;

// --- helpers for transports (what node:http + `new URL(req.url, 'http://localhost')` did) ---

struct RequestTarget {
  std::string path;
  UrlSearchParams query;
};

/**
 * `new URL(target, 'http://localhost')` → `{ pathname, searchParams }`: absolute-form targets
 * lose their scheme/authority, '\\' is '/', dot segments (incl. %2e forms) are resolved,
 * characters of the path percent-encode set are %XX-encoded, the fragment is dropped.
 */
RequestTarget parseRequestTarget(std::string_view target);

/**
 * IncomingMessage#headers as node-server's toHeaders saw them: names lower-cased; duplicates of
 * single-value headers (host, authorization, content-type, ...) keep the first; `cookie` joins
 * with "; ", every other duplicate (set-cookie included) with ", ".
 */
Headers mergeRequestHeaders(const std::vector<std::pair<std::string, std::string>>& raw);

}  // namespace conflux::adapters::http
