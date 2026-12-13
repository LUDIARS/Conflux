#pragma once
/**
 * Minimal JSON HTTP client for Cc. It only classifies transport results; meaning is
 * decided by each gateway. Connection failures are `not_connected` (nothing delivered),
 * timeouts are `unknown` (may have been delivered).
 */
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "shared/external-outcome.hpp"
#include "shared/json.hpp"

namespace conflux::adapters::cc {

/** A Cc HTTP response. `body`: nullopt = empty text (undefined); parsed JSON; or the raw text as a JSON string when it is not JSON. */
struct CcResponse {
  int status = 0;
  std::optional<Json> body;
};

/** `{kind:'response'} | {kind:'not_connected'} | {kind:'unknown'}`; the latter two reuse the ExternalOutcome structs. */
using HttpOutcome = std::variant<CcResponse, NotConnected, UnknownOutcome>;

// ---- transport port (TS: FetchLike) ----

struct TransportRequest {
  std::string method;
  /** Absolute URL: base URL + path (path may carry a query). */
  std::string url;
  /** Header names lower case, in send order. */
  std::vector<std::pair<std::string, std::string>> headers;
  std::optional<std::string> body;
  /** Whole-exchange deadline (connect + send + full response body), like the TS AbortController timer. */
  int timeoutMs = 0;
};

struct TransportResponse {
  int status = 0;
  /** Raw response body bytes (decoded by the client as UTF-8, BOM stripped, like Response#text). */
  std::string body;
};

/**
 * Failure raised by a transport instead of returning a response.
 * - `timedOut`: the deadline passed (TS: controller.signal.aborted) → unknown, "Cc 応答タイムアウト".
 * - otherwise `code` is the Node-style error code when known. Codes raised before any connection
 *   exists (ECONNREFUSED, ENOTFOUND, EHOSTUNREACH, ENETUNREACH, EAI_AGAIN, and the C++-only
 *   HTTPS_UNSUPPORTED for an https base URL on a transport without TLS) → not_connected;
 *   anything else (ECONNRESET, ...) → unknown.
 */
class CcTransportError : public std::runtime_error {
 public:
  CcTransportError(std::optional<std::string> errorCode, bool deadlinePassed, const std::string& what = "Cc transport error")
      : std::runtime_error(what), code(std::move(errorCode)), timedOut(deadlinePassed) {}
  static CcTransportError connection(const std::string& errorCode) { return CcTransportError(errorCode, false, errorCode); }
  static CcTransportError timeout() { return CcTransportError(std::nullopt, true, "timeout"); }

  std::optional<std::string> code;
  bool timedOut = false;
};

/** HTTP transport used by CcHttpClient; tests pass a fake (as TS tests passed fetchImpl). Must be thread safe. */
class CcTransport {
 public:
  virtual ~CcTransport() = default;
  /** Returns any HTTP status (no exception for 4xx/5xx); throws CcTransportError (or anything else → unclassified). */
  virtual TransportResponse send(const TransportRequest& request) = 0;
};

class CcHttpClient {
 public:
  /** Trailing '/' of baseUrl are removed. */
  CcHttpClient(std::string baseUrl, std::shared_ptr<CcTransport> transport, int timeoutMs);

  /**
   * Sends `accept: application/json`, plus `content-type: application/json; charset=utf-8` and
   * JSON.stringify(body) when a body is given; `headers` override those. Never throws.
   */
  HttpOutcome request(const std::string& method, const std::string& path, const std::optional<Json>& body = std::nullopt,
                      const std::vector<std::pair<std::string, std::string>>& headers = {}) const;

  const std::string& baseUrl() const { return baseUrl_; }
  int timeoutMs() const { return timeoutMs_; }

 private:
  std::string baseUrl_;
  std::shared_ptr<CcTransport> transport_;
  int timeoutMs_;
};

/** Short human detail of an error body: the string itself, or body.error / body.message, cut to 200 UTF-16 units. */
std::string detailOf(const std::optional<Json>& body);

}  // namespace conflux::adapters::cc
