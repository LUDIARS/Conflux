#include "adapters/http/hook-auth.hpp"

#include "adapters/http/request-parsing.hpp"
#include "adapters/http/responses.hpp"

namespace conflux::adapters::http {

namespace {

bool fromLoopback(const HttpRequest& req) {
  if (!req.remoteAddress) return false;
  const std::string& a = *req.remoteAddress;
  return a == "127.0.0.1" || a == "::1" || a == "::ffff:127.0.0.1";
}

/** crypto.timingSafeEqual after the length check: time depends only on the length. */
bool timingSafeEqual(const std::string& a, const std::string& b) {
  unsigned char diff = 0;
  for (std::size_t i = 0; i < a.size(); ++i) diff |= static_cast<unsigned char>(a[i] ^ b[i]);
  return diff == 0;
}

}  // namespace

std::optional<HttpResponse> checkHookToken(const HttpRequest& req, const HookAccess& access) {
  if (!access.hookToken || access.hookToken->empty()) {
    if (access.mode != config::ConfluxMode::Solo || !fromLoopback(req)) {
      return jsonResponse(503, Json{
                                   {"error", "hook_intake_not_configured"},
                                   {"message", access.mode == config::ConfluxMode::Solo
                                                   ? "ソロモードで CONFLUX_HOOK_TOKEN が未設定のため、この PC の中 (loopback) からのトークン無しの要求だけを受け付けます"
                                                   : "CONFLUX_HOOK_TOKEN が未設定のためフックを受け付けません"},
                               });
    }
    if (req.header("authorization")) return jsonResponse(401, Json{{"error", "unauthenticated"}});
    return std::nullopt;
  }
  const std::string given = bearerToken(req).value_or("");
  const std::string& secret = *access.hookToken;
  if (given.size() != secret.size() || !timingSafeEqual(given, secret)) return jsonResponse(401, Json{{"error", "unauthenticated"}});
  return std::nullopt;
}

}  // namespace conflux::adapters::http
