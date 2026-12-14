#include "adapters/http/router.hpp"

#include <optional>

#include "adapters/http/request-parsing.hpp"
#include "adapters/http/responses.hpp"
#include "adapters/js-semantics.hpp"

namespace conflux::adapters::http {

namespace {

std::vector<std::string> split(std::string_view path) {
  std::vector<std::string> out;
  std::size_t start = 0;
  while (start <= path.size()) {
    std::size_t end = path.find('/', start);
    if (end == std::string_view::npos) end = path.size();
    if (end > start) out.emplace_back(path.substr(start, end - start));
    start = end + 1;
  }
  return out;
}

}  // namespace

Router& Router::add(std::string method, std::string_view pattern, RouteHandler handler, std::vector<std::string> queryKeys) {
  routes_.push_back(Route{std::move(method), split(pattern), std::move(handler), std::move(queryKeys)});
  return *this;
}

HttpResponse Router::handle(const HttpRequest& req) const {
  const auto parts = split(req.path);
  for (const auto& route : routes_) {
    if (route.method != req.method || route.segments.size() != parts.size()) continue;
    std::optional<RouteParams> params = RouteParams{};
    for (std::size_t i = 0; i < parts.size(); ++i) {
      const std::string& seg = route.segments[i];
      if (!seg.empty() && seg.front() == ':') {
        (*params)[seg.substr(1)] = decodeURIComponent(parts[i]);
      } else if (seg != parts[i]) {
        params.reset();
        break;
      }
    }
    if (!params) continue;
    // Only the declared query names reach the handler, each at most once.
    std::vector<std::pair<std::string, std::string>> declared;
    for (const auto& name : route.queryKeys) {
      const auto values = req.query.getAll(name);
      if (values.size() > 1) {
        return jsonResponse(400, Json{{"error", "bad_request"}, {"message", "duplicate query parameter: " + name}});
      }
      if (!values.empty()) declared.emplace_back(name, values.front());
    }
    HttpRequest scoped = req;
    scoped.query = UrlSearchParams(std::move(declared));
    try {
      return route.handler(scoped, *params);
    } catch (const BadRequestError& error) {
      return jsonResponse(400, Json{{"error", "bad_request"}, {"message", error.what()}});
    }
  }
  return jsonResponse(404, Json{{"error", "not_found"}});
}

}  // namespace conflux::adapters::http
