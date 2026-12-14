#include "adapters/cc/cc-http-client.hpp"

#include <array>
#include <string_view>

#include "adapters/http/responses.hpp"
#include "adapters/js-semantics.hpp"
#include "shared/text.hpp"

namespace conflux::adapters::cc {

namespace {

/** Errors raised before a connection exists, so the request cannot have been delivered. */
constexpr std::array<std::string_view, 6> CONNECTION_ERRORS{"ECONNREFUSED", "ENOTFOUND", "EHOSTUNREACH", "ENETUNREACH", "EAI_AGAIN",
                                                             "HTTPS_UNSUPPORTED"};

bool isConnectionError(const std::string& code) {
  for (auto c : CONNECTION_ERRORS) {
    if (c == code) return true;
  }
  return false;
}

}  // namespace

CcHttpClient::CcHttpClient(std::string baseUrl, std::shared_ptr<CcTransport> transport, int timeoutMs)
    : baseUrl_(std::move(baseUrl)), transport_(std::move(transport)), timeoutMs_(timeoutMs) {
  while (!baseUrl_.empty() && baseUrl_.back() == '/') baseUrl_.pop_back();
}

HttpOutcome CcHttpClient::request(const std::string& method, const std::string& path, const std::optional<Json>& body,
                                  const std::vector<std::pair<std::string, std::string>>& headers) const {
  TransportRequest req;
  req.method = method;
  req.url = baseUrl_ + path;
  req.timeoutMs = timeoutMs_;
  // `{ accept, content-type?, ...headers }`: a later key replaces an earlier one in place.
  auto put = [&](const std::string& name, const std::string& value) {
    for (auto& h : req.headers) {
      if (h.first == name) {
        h.second = value;
        return;
      }
    }
    req.headers.emplace_back(name, value);
  };
  put("accept", "application/json");
  if (body) put("content-type", "application/json; charset=utf-8");
  for (const auto& [k, v] : headers) put(k, v);
  if (body) req.body = http::stringifyJson(*body);
  try {
    const TransportResponse response = transport_->send(req);
    const std::string text = decodeUtf8Lossy(response.body, true);
    CcResponse out{response.status, std::nullopt};
    if (!text.empty()) {
      try {
        out.body = Json::parse(text);
      } catch (const Json::exception&) {
        out.body = Json(text);  // Non-JSON error pages are passed through as text for the detail message.
      }
    }
    return out;
  } catch (const CcTransportError& error) {
    if (error.timedOut) return UnknownOutcome{"Cc 応答タイムアウト (" + std::to_string(timeoutMs_) + "ms)"};
    if (error.code && isConnectionError(*error.code)) return NotConnected{"Cc に接続できません (" + *error.code + ")"};
    return UnknownOutcome{"Cc 通信エラー (" + error.code.value_or("unclassified") + ")"};
  } catch (...) {
    return UnknownOutcome{"Cc 通信エラー (unclassified)"};
  }
}

std::string detailOf(const std::optional<Json>& body) {
  if (body && body->is_string()) return utf16Prefix(body->get_ref<const std::string&>(), 200);
  if (body && body->is_object()) {
    for (const char* key : {"error", "message"}) {
      auto it = body->find(key);
      if (it != body->end() && it->is_string()) {
        const auto& text = it->get_ref<const std::string&>();
        // `typeof b.error === 'string' ? b.error : ...` picks error even when empty; '' then falls to 'no detail'.
        if (text.empty()) return "no detail";
        return utf16Prefix(text, 200);
      }
    }
  }
  return "no detail";
}

}  // namespace conflux::adapters::cc
