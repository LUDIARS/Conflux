#pragma once
#include <string>
#include <string_view>
#include <vector>

#include "adapters/http/http-types.hpp"

namespace conflux::adapters::http {

/**
 * Tiny path router: `/projects/:code/variants/:id` style patterns, exact segment count.
 * Routes are added at startup; `handle` is const and safe to call from many threads.
 */
class Router {
 public:
  Router& add(std::string method, std::string_view pattern, RouteHandler handler);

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
  };
  std::vector<Route> routes_;
};

}  // namespace conflux::adapters::http
