// CcHttpClient + commandOutcome classification with a fake transport (the TS tests passed a
// fake fetchImpl). Mirrors the transport-level expectations of the TS cc-gateways test
// (`404 and connection refusal are not_connected; 5xx is unknown; 4xx rejected`, and
// `a spawn 2xx without session_id is unknown, not success`); the gateway cases themselves
// are ported with the gateways.
#include <doctest/doctest.h>

#include <functional>
#include <mutex>

#include "adapters/cc/cc-http-client.hpp"
#include "adapters/cc/status-mapping.hpp"

using namespace conflux;
using namespace conflux::adapters::cc;

namespace {

class FakeTransport : public CcTransport {
 public:
  explicit FakeTransport(std::function<TransportResponse(const TransportRequest&)> respond) : respond_(std::move(respond)) {}
  TransportResponse send(const TransportRequest& request) override {
    {
      std::lock_guard lock(mu_);
      sent.push_back(request);
    }
    return respond_(request);
  }
  std::vector<TransportRequest> sent;

 private:
  std::mutex mu_;
  std::function<TransportResponse(const TransportRequest&)> respond_;
};

struct Harness {
  std::shared_ptr<FakeTransport> transport;
  CcHttpClient client;
};

Harness client(std::function<TransportResponse(const TransportRequest&)> respond) {
  auto t = std::make_shared<FakeTransport>(std::move(respond));
  return Harness{t, CcHttpClient("http://cc.test/", t, 1000)};
}

TransportResponse json(int status, const Json& body) { return TransportResponse{status, body.dump()}; }

std::optional<AcceptedTrue> acceptAny(const std::optional<Json>&) { return AcceptedTrue{}; }

std::optional<std::string> acceptSession(const std::optional<Json>& body) {
  if (!body || !body->is_object()) return std::nullopt;
  auto it = body->find("session_id");
  if (it == body->end() || !it->is_string() || it->get<std::string>().empty()) return std::nullopt;
  return it->get<std::string>();
}

template <class T>
ExternalOutcome<T> post(const Harness& h, std::optional<T> (*accept)(const std::optional<Json>&)) {
  return commandOutcome<T>(h.client.request("POST", "/v1/x", Json{{"a", 1}}), accept);
}

}  // namespace

TEST_SUITE("cc http client") {
  TEST_CASE("sends JSON to the base URL without its trailing slash") {
    auto h = client([](const TransportRequest&) { return json(200, Json{{"ok", true}}); });
    const auto out = h.client.request("POST", "/v1/harness/select", Json{{"session_id", "sess-1"}}, {{"authorization", "Bearer t"}});
    REQUIRE(std::holds_alternative<CcResponse>(out));
    CHECK(std::get<CcResponse>(out).status == 200);
    CHECK(std::get<CcResponse>(out).body == Json{{"ok", true}});
    const auto& s = h.transport->sent.at(0);
    CHECK(s.url == "http://cc.test/v1/harness/select");
    CHECK(s.method == "POST");
    CHECK(s.body == std::optional<std::string>(R"({"session_id":"sess-1"})"));
    CHECK(s.timeoutMs == 1000);
    CHECK(s.headers == std::vector<std::pair<std::string, std::string>>{
                           {"accept", "application/json"}, {"content-type", "application/json; charset=utf-8"}, {"authorization", "Bearer t"}});
  }

  TEST_CASE("GET sends no body or content type; empty and non-JSON bodies") {
    auto h = client([](const TransportRequest& r) {
      if (r.url.find("empty") != std::string::npos) return TransportResponse{204, ""};
      return TransportResponse{502, "\xEF\xBB\xBF<html>Bad gateway</html>"};
    });
    const auto empty = h.client.request("GET", "/empty?k=1");
    CHECK_FALSE(std::get<CcResponse>(empty).body.has_value());
    CHECK_FALSE(h.transport->sent.at(0).body.has_value());
    CHECK(h.transport->sent.at(0).headers.size() == 1);
    const auto page = h.client.request("GET", "/page");
    CHECK(std::get<CcResponse>(page).body == Json("<html>Bad gateway</html>"));
  }

  TEST_CASE("transport failures: refusal is not_connected, timeout and resets are unknown") {
    auto reason = [](const HttpOutcome& o) -> std::string {
      if (auto n = std::get_if<NotConnected>(&o)) return "not_connected: " + n->reason;
      if (auto u = std::get_if<UnknownOutcome>(&o)) return "unknown: " + u->reason;
      return "response";
    };
    CHECK(reason(client([](const TransportRequest&) -> TransportResponse { throw CcTransportError::connection("ECONNREFUSED"); })
                     .client.request("GET", "/")) == "not_connected: Cc に接続できません (ECONNREFUSED)");
    CHECK(reason(client([](const TransportRequest&) -> TransportResponse { throw CcTransportError::connection("ENOTFOUND"); })
                     .client.request("GET", "/")) == "not_connected: Cc に接続できません (ENOTFOUND)");
    CHECK(reason(client([](const TransportRequest&) -> TransportResponse { throw CcTransportError::timeout(); }).client.request("GET", "/")) ==
          "unknown: Cc 応答タイムアウト (1000ms)");
    CHECK(reason(client([](const TransportRequest&) -> TransportResponse { throw CcTransportError::connection("ECONNRESET"); })
                     .client.request("GET", "/")) == "unknown: Cc 通信エラー (ECONNRESET)");
    CHECK(reason(client([](const TransportRequest&) -> TransportResponse { throw CcTransportError(std::nullopt, false); }).client.request("GET", "/")) ==
          "unknown: Cc 通信エラー (unclassified)");
    CHECK(reason(client([](const TransportRequest&) -> TransportResponse { throw std::runtime_error("boom"); }).client.request("GET", "/")) ==
          "unknown: Cc 通信エラー (unclassified)");
  }

  TEST_CASE("404 and connection refusal are not_connected; 5xx is unknown; 4xx rejected") {
    CHECK(std::holds_alternative<NotConnected>(post(client([](auto&) { return TransportResponse{404, ""}; }), acceptAny)));
    CHECK(std::holds_alternative<NotConnected>(post(client([](auto&) { return TransportResponse{405, ""}; }), acceptAny)));
    CHECK(std::holds_alternative<NotConnected>(
        post(client([](auto&) -> TransportResponse { throw CcTransportError::connection("ECONNREFUSED"); }), acceptAny)));
    CHECK(std::holds_alternative<UnknownOutcome>(post(client([](auto&) { return TransportResponse{503, ""}; }), acceptAny)));
    const auto rejected = post(client([](auto&) { return json(409, Json{{"error", "mismatch"}}); }), acceptAny);
    REQUIRE(std::holds_alternative<Rejected>(rejected));
    CHECK(std::get<Rejected>(rejected).status == 409);
    CHECK(std::get<Rejected>(rejected).detail == "mismatch");
    CHECK(describeExternalOutcome(post(client([](auto&) { return TransportResponse{404, ""}; }), acceptAny)) == "未接続: Cc に経路がありません (404)");
    CHECK(describeExternalOutcome(post(client([](auto&) { return TransportResponse{500, ""}; }), acceptAny)) == "結果不明: Cc エラー 500");
    CHECK(describeExternalOutcome(post(client([](auto&) { return TransportResponse{302, ""}; }), acceptAny)) == "結果不明: 想定外のステータス 302");
  }

  TEST_CASE("a 2xx without the required member is unknown, not success") {
    const auto missing = post(client([](auto&) { return json(200, Json::object()); }), acceptSession);
    CHECK(describeExternalOutcome(missing) == "結果不明: Cc の応答に必要な項目がありません");
    const auto ok = post(client([](auto&) { return json(201, Json{{"session_id", "s1"}}); }), acceptSession);
    REQUIRE(std::holds_alternative<Accepted<std::string>>(ok));
    CHECK(std::get<Accepted<std::string>>(ok).value == "s1");
  }

  TEST_CASE("detailOf") {
    CHECK(detailOf(std::nullopt) == "no detail");
    CHECK(detailOf(Json("plain text")) == "plain text");
    CHECK(detailOf(Json{{"message", "m"}}) == "m");
    CHECK(detailOf(Json{{"error", 1}, {"message", "m"}}) == "m");
    CHECK(detailOf(Json{{"error", ""}, {"message", "m"}}) == "no detail");
    CHECK(detailOf(Json::array({"x"})) == "no detail");
    std::string longText;
    for (int i = 0; i < 250; ++i) longText += "あ";
    CHECK(detailOf(Json(longText)).size() == 600u);
  }
}
