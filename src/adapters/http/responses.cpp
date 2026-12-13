#include "adapters/http/responses.hpp"

#include <array>
#include <string_view>

namespace conflux::adapters::http {

std::string stringifyJson(const Json& data) { return data.dump(-1, ' ', false, Json::error_handler_t::replace); }

HttpResponse jsonResponse(int status, const Json& data) {
  return HttpResponse{status, {{"content-type", "application/json; charset=utf-8"}}, stringifyJson(data)};
}

HttpResponse htmlResponse(int status, std::string html) {
  return HttpResponse{status, {{"content-type", "text/html; charset=utf-8"}}, std::move(html)};
}

HttpResponse redirect(std::string location) { return HttpResponse{303, {{"location", std::move(location)}}, ""}; }

namespace {

template <std::size_t N>
bool in(const std::array<std::string_view, N>& set, const std::string& code) {
  for (auto s : set) {
    if (s == code) return true;
  }
  return false;
}

constexpr std::array<std::string_view, 3> FORBIDDEN{"forbidden", "role_mapping_undecided", "conflux_flow_not_enabled"};
constexpr std::array<std::string_view, 6> CONFLICT{"duplicate_tide", "duplicate_variant", "rule_conflict", "playtest_result_conflict",
                                                   "variant_capacity_reached", "tide_closed"};
constexpr std::array<std::string_view, 2> BAD_REQUEST{"invalid_closure", "invalid_query"};

bool endsWith(const std::string& s, std::string_view suffix) {
  return s.size() >= suffix.size() && s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0;
}

}  // namespace

int statusOf(const DomainError& error) {
  if (error.code == "unauthenticated") return 401;
  if (in(BAD_REQUEST, error.code)) return 400;
  if (in(FORBIDDEN, error.code)) return 403;
  if (endsWith(error.code, "_not_found")) return 404;
  if (in(CONFLICT, error.code)) return 409;
  if (error.code == "identity_unavailable") return 503;
  return 422;
}

}  // namespace conflux::adapters::http
