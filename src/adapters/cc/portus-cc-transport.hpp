#pragma once
/**
 * CcTransport over portus::fetch: the C++ stand-in for the global `fetch` the TS main handed to
 * CcHttpClient. Blocking; safe to call from many threads at once (one connection per exchange,
 * `Connection: close`).
 *
 * - `timeoutMs` bounds the whole exchange, redirects included (connect + send + full body);
 *   passing it → CcTransportError::timeout().
 * - Name resolution failure → connection("ENOTFOUND"); no address accepted the connection →
 *   connection("ECONNREFUSED") (Portus does not tell refused from unreachable; both are
 *   "not delivered"). Failures after the connection exists → ECONNRESET (reset / closed early /
 *   truncated), EPROTO (unparsable response), ERR_TLS (handshake / certificate),
 *   ERR_RESPONSE_TOO_LARGE (over maxResponseBytes). Everything else (bad URL, bad redirect
 *   target, more than 20 redirects) is thrown as a plain std exception → "unclassified".
 * - Redirects follow WHATWG fetch (`redirect: 'follow'`): 301/302/303/307/308 with a Location,
 *   at most 20; 301/302 turn POST into GET and 303 turns anything but GET/HEAD into GET, dropping
 *   the body and its content-* headers; 307/308 resend method and body; a cross-origin hop drops
 *   authorization / proxy-authorization / cookie.
 * - Any HTTP status is returned as is.
 */
#include <cstddef>
#include <optional>
#include <string>

#include "adapters/cc/cc-http-client.hpp"

namespace conflux::adapters::cc {

struct PortusCcTransportOptions {
  /** PEM CA bundle for https; empty = OS / OpenSSL default store. */
  std::string caFile;
  /** Portus refuses larger bodies (fetch has no limit). */
  std::size_t maxResponseBytes = 16 * 1024 * 1024;
  int maxRedirects = 20;
};

class PortusCcTransport : public CcTransport {
 public:
  explicit PortusCcTransport(PortusCcTransportOptions options = {});
  TransportResponse send(const TransportRequest& request) override;

 private:
  PortusCcTransportOptions options_;
};

/**
 * `new URL(location, base).href` for http(s) URLs as the redirect step needs it: absolute,
 * scheme-relative, absolute-path, query-only, fragment-only and relative-path references, dot
 * segments removed, fragment dropped, bytes the request line cannot carry %XX-encoded.
 * nullopt when the result is not an http(s) URL.
 */
std::optional<std::string> resolveRedirectUrl(const std::string& base, const std::string& location);

}  // namespace conflux::adapters::cc
