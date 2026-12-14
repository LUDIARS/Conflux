#pragma once
#include <string>
#include <string_view>
#include <vector>

#include "adapters/http/http-types.hpp"

namespace conflux::adapters::http {

/**
 * Tiny path router: `/projects/:code/variants/:id` style patterns, exact segment count.
 * Routes are added at startup; `handle` is const and safe to call from many threads.
 *
 * Query parameters are opt-in per route: a handler only sees the names its route declares in
 * `queryKeys` (none by default), so a name the transport mixed in (path variables, body keys)
 * or one a client added can never reach a handler. A declared name given more than once is
 * ambiguous and answered 400 rather than guessed.
 */
class Router {
 public:
  Router& add(std::string method, std::string_view pattern, RouteHandler handler, std::vector<std::string> queryKeys = {});

  /**
   * First matching route wins. BadRequestError from a handler → 400 {error: bad_request, message};
   * no match → 404 {error: not_found}. Any other exception (incl. UriError from a malformed
   * `%` escape in a parameter segment) propagates to the transport, which answers 500.
   */
  HttpResponse handle(const HttpRequest& req) const;

 private:
  struct Route {
    std::string method;
    std::vector<std::string> segments;
    RouteHandler handler;
    std::vector<std::string> queryKeys;
  };
  std::vector<Route> routes_;
};

}  // namespace conflux::adapters::http
