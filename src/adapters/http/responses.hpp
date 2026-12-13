#pragma once
#include <string>

#include "adapters/http/http-types.hpp"
#include "shared/json.hpp"
#include "shared/result.hpp"

namespace conflux::adapters::http {

/** `JSON.stringify(data)` body with `content-type: application/json; charset=utf-8`. */
HttpResponse jsonResponse(int status, const Json& data);

HttpResponse htmlResponse(int status, std::string html);

/** 303 See Other with only a `location` header and an empty body. */
HttpResponse redirect(std::string location);

/** Maps a domain error code to an HTTP status. */
int statusOf(const DomainError& error);

/** Serialises like JSON.stringify (UTF-8 kept, invalid UTF-8 replaced by U+FFFD instead of throwing). */
std::string stringifyJson(const Json& data);

/**
 * Success: `jsonResponse(successStatus, value)` using the value's ADL `to_json`.
 * Failure: `jsonResponse(statusOf(e), {error: code, message})`.
 */
template <class T>
HttpResponse resultResponse(const Result<T>& result, int successStatus = 200) {
  if (!result.ok()) return jsonResponse(statusOf(result.error()), Json{{"error", result.error().code}, {"message", result.error().message}});
  return jsonResponse(successStatus, Json(result.value()));
}

/** `Result<void>` success: JSON.stringify(undefined) gives no body at all. */
template <>
inline HttpResponse resultResponse<Unit>(const Result<Unit>& result, int successStatus) {
  if (!result.ok()) return jsonResponse(statusOf(result.error()), Json{{"error", result.error().code}, {"message", result.error().message}});
  return HttpResponse{successStatus, {{"content-type", "application/json; charset=utf-8"}}, ""};
}

}  // namespace conflux::adapters::http
