// Real-socket tests for PortusCcTransport (src/adapters/cc/portus-cc-transport.hpp): the CcTransport
// contract of cc-http-client.hpp (status passthrough, timeout / connection classification) and
// fetch-style redirect following. The upstream is a tiny Portus server on 127.0.0.1.
#include <doctest/doctest.h>

#include <chrono>
#include <mutex>
#include <string>
#include <thread>
#include <variant>
#include <vector>

#include "adapters/cc/cc-http-client.hpp"
#include "adapters/cc/portus-cc-transport.hpp"
#include "portus/event_loop.hpp"
#include "portus/http.hpp"
#include "portus/socket.hpp"

using namespace conflux;
using namespace conflux::adapters::cc;

namespace {

struct Seen {
  std::string method;
  std::string path;
  std::string body;
  std::string contentType;
  std::string authorization;
};

/** Upstream that records what reached `/target` and answers redirects per path. */
class Upstream {
 public:
  Upstream() {
    portus::HttpServerOptions o;
    o.worker_threads = 2;
    auto record = [this](portus::RequestContext& ctx) {
      std::lock_guard<std::mutex> lock(mu_);
      seen_.push_back(Seen{ctx.method, ctx.path, ctx.body, ctx.headers.get("content-type"), ctx.headers.get("authorization")});
      return portus::Reply(200, "{\"at\":\"" + ctx.path + "\"}", {{"content-type", "application/json"}});
    };
    auto redirectTo = [](int status, std::string location) {
      return [status, location](portus::RequestContext&) { return portus::Reply(status, "", {{"location", location}}); };
    };
    for (const char* m : {"GET", "POST", "PUT"}) {
      o.routes.emplace_back(m, "/target", record);
      o.routes.emplace_back(m, "/dir/target", record);
      for (int s : {301, 302, 303, 307, 308}) o.routes.emplace_back(m, "/r" + std::to_string(s), redirectTo(s, "/target"));
      o.routes.emplace_back(m, "/to", [](portus::RequestContext& ctx) { return portus::Reply(307, "", {{"location", ctx.query.at("u").as_string()}}); });
    }
    o.routes.emplace_back("GET", "/status/{code:number}", [](portus::RequestContext& ctx) {
      const int code = static_cast<int>(ctx.params.at("code").as_number());
      return portus::Reply(code, "{\"error\":\"e" + std::to_string(code) + "\"}", {{"content-type", "application/json"}});
    });
    o.routes.emplace_back("GET", "/text", [](portus::RequestContext&) { return portus::Reply(502, "<html>bad gateway</html>"); });
    o.routes.emplace_back("GET", "/loop/{n:number}", [](portus::RequestContext& ctx) {
      const int n = static_cast<int>(ctx.params.at("n").as_number());
      return portus::Reply(302, "", {{"location", "/loop/" + std::to_string(n + 1)}});
    });
    o.routes.emplace_back("GET", "/chain/{n:number}", [](portus::RequestContext& ctx) {
      const int n = static_cast<int>(ctx.params.at("n").as_number());
      if (n >= 20) return portus::Reply(200, "{\"hops\":20}");
      return portus::Reply(302, "", {{"location", "/chain/" + std::to_string(n + 1)}});
    });
    o.routes.emplace_back("GET", "/dir/rel", redirectTo(302, "target?x=1"));
    o.routes.emplace_back("GET", "/no-location", [](portus::RequestContext&) { return portus::Reply(302, "moved"); });
    o.routes.emplace_back("GET", "/bad-scheme", redirectTo(302, "ftp://example.com/x"));
    o.routes.emplace_back("GET", "/slow", [](portus::RequestContext&) {
      std::this_thread::sleep_for(std::chrono::milliseconds(400));
      return portus::Reply(200, "late");
    });
    server_ = std::make_unique<portus::HttpServer>(loop_.loop(), std::move(o));
    port = server_->listen(0, "127.0.0.1");
  }
  ~Upstream() { server_->close(); }

  std::string url(const std::string& path) const { return "http://127.0.0.1:" + std::to_string(port) + path; }
  std::vector<Seen> seen() {
    std::lock_guard<std::mutex> lock(mu_);
    return seen_;
  }

  int port = 0;

 private:
  portus::LoopThread loop_;
  std::unique_ptr<portus::HttpServer> server_;
  std::mutex mu_;
  std::vector<Seen> seen_;
};

TransportRequest req(const std::string& method, const std::string& url, std::optional<std::string> body = std::nullopt, int timeoutMs = 5000) {
  TransportRequest r;
  r.method = method;
  r.url = url;
  r.timeoutMs = timeoutMs;
  r.body = std::move(body);
  r.headers = {{"accept", "application/json"}, {"authorization", "Bearer secret"}};
  if (r.body) r.headers.emplace_back("content-type", "application/json; charset=utf-8");
  return r;
}

/** A port nobody listens on (bound, then closed). */
int closedPort() {
  const portus::Listener l = portus::listen_tcp("127.0.0.1", 0);
  const int port = l.port;
  portus::close_socket(l.fd);
  return port;
}

}  // namespace

TEST_SUITE("portus cc transport") {
  TEST_CASE("returns every HTTP status with its body instead of throwing") {
    Upstream up;
    PortusCcTransport t;
    for (int code : {200, 201, 400, 401, 404, 409, 422, 500, 503}) {
      CAPTURE(code);
      const auto res = t.send(req("GET", up.url("/status/" + std::to_string(code))));
      CHECK(res.status == code);
      CHECK(res.body == "{\"error\":\"e" + std::to_string(code) + "\"}");
    }
    CHECK(t.send(req("GET", up.url("/text"))).body == "<html>bad gateway</html>");
  }

  TEST_CASE("sends method, headers and body as given") {
    Upstream up;
    PortusCcTransport t;
    const auto res = t.send(req("POST", up.url("/target"), std::string(R"({"a":1})")));
    CHECK(res.status == 200);
    REQUIRE(up.seen().size() == 1);
    CHECK(up.seen()[0].method == "POST");
    CHECK(up.seen()[0].body == R"({"a":1})");
    CHECK(up.seen()[0].contentType == "application/json; charset=utf-8");
    CHECK(up.seen()[0].authorization == "Bearer secret");
  }

  TEST_CASE("a closed port is a connection error (ECONNREFUSED) → not_connected") {
    PortusCcTransport t;
    const int port = closedPort();
    try {
      t.send(req("GET", "http://127.0.0.1:" + std::to_string(port) + "/x"));
      FAIL("expected CcTransportError");
    } catch (const CcTransportError& e) {
      CHECK_FALSE(e.timedOut);
      CHECK(e.code == std::optional<std::string>("ECONNREFUSED"));
    }
    // Windows retries the SYN before reporting a refusal (~2 s), so the budget must clear that,
    // otherwise the deadline passes first and the failure is (correctly) classified as a timeout.
    CcHttpClient client("http://127.0.0.1:" + std::to_string(port), std::make_shared<PortusCcTransport>(), 10000);
    const auto outcome = client.request("GET", "/v1/project-codes");
    REQUIRE(std::holds_alternative<NotConnected>(outcome));
    CHECK(std::get<NotConnected>(outcome).reason == "Cc に接続できません (ECONNREFUSED)");
  }

  TEST_CASE("an upstream that never answers is a timeout over the whole exchange → unknown") {
    const portus::Listener silent = portus::listen_tcp("127.0.0.1", 0);  // accepts (backlog) but never replies
    PortusCcTransport t;
    const auto started = std::chrono::steady_clock::now();
    try {
      t.send(req("GET", "http://127.0.0.1:" + std::to_string(silent.port) + "/x", std::nullopt, 200));
      FAIL("expected CcTransportError");
    } catch (const CcTransportError& e) {
      CHECK(e.timedOut);
    }
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - started).count();
    CHECK(ms >= 190);
    CHECK(ms < 2000);

    CcHttpClient client("http://127.0.0.1:" + std::to_string(silent.port), std::make_shared<PortusCcTransport>(), 150);
    const auto outcome = client.request("POST", "/v1/x", Json{{"a", 1}});
    REQUIRE(std::holds_alternative<UnknownOutcome>(outcome));
    CHECK(std::get<UnknownOutcome>(outcome).reason == "Cc 応答タイムアウト (150ms)");
    portus::close_socket(silent.fd);
  }

  TEST_CASE("a slow body counts against the same deadline") {
    Upstream up;
    PortusCcTransport t;
    CHECK_THROWS_AS(t.send(req("GET", up.url("/slow"), std::nullopt, 150)), CcTransportError);
    CHECK(t.send(req("GET", up.url("/slow"), std::nullopt, 3000)).body == "late");
  }

  TEST_CASE("an unresolvable host is ENOTFOUND → not_connected") {
    PortusCcTransport t;
    try {
      t.send(req("GET", "http://conflux-test.invalid/x", std::nullopt, 3000));
      FAIL("expected CcTransportError");
    } catch (const CcTransportError& e) {
      if (e.timedOut) {
        MESSAGE("name resolution timed out in this environment");
      } else {
        CHECK(e.code == std::optional<std::string>("ENOTFOUND"));
      }
    }
  }

  TEST_CASE("follows 301/302/303 as fetch does: POST becomes GET without body or content-type") {
    for (int status : {301, 302, 303}) {
      CAPTURE(status);
      Upstream up;
      PortusCcTransport t;
      const auto res = t.send(req("POST", up.url("/r" + std::to_string(status)), std::string(R"({"a":1})")));
      CHECK(res.status == 200);
      CHECK(res.body == R"({"at":"/target"})");
      REQUIRE(up.seen().size() == 1);
      CHECK(up.seen()[0].method == "GET");
      CHECK(up.seen()[0].body.empty());
      CHECK(up.seen()[0].contentType.empty());
      CHECK(up.seen()[0].authorization == "Bearer secret");  // same origin keeps credentials
    }
    // 301/302 keep a PUT; 303 turns it into GET.
    {
      Upstream up;
      PortusCcTransport t;
      t.send(req("PUT", up.url("/r302"), std::string("{}")));
      t.send(req("PUT", up.url("/r303"), std::string("{}")));
      REQUIRE(up.seen().size() == 2);
      CHECK(up.seen()[0].method == "PUT");
      CHECK(up.seen()[0].body == "{}");
      CHECK(up.seen()[1].method == "GET");
    }
  }

  TEST_CASE("follows 307/308 keeping method and body") {
    for (int status : {307, 308}) {
      CAPTURE(status);
      Upstream up;
      PortusCcTransport t;
      CHECK(t.send(req("POST", up.url("/r" + std::to_string(status)), std::string(R"({"a":1})"))).status == 200);
      REQUIRE(up.seen().size() == 1);
      CHECK(up.seen()[0].method == "POST");
      CHECK(up.seen()[0].body == R"({"a":1})");
      CHECK(up.seen()[0].contentType == "application/json; charset=utf-8");
    }
  }

  TEST_CASE("relative Location, 20 hops allowed, the 21st redirect is an unclassified error") {
    Upstream up;
    PortusCcTransport t;
    CHECK(t.send(req("GET", up.url("/dir/rel"))).body == R"({"at":"/dir/target"})");
    CHECK(t.send(req("GET", up.url("/chain/0"))).status == 200);
    CHECK_THROWS_WITH_AS(t.send(req("GET", up.url("/loop/0"))), "redirect count exceeded", std::runtime_error);
    CHECK_THROWS_AS(t.send(req("GET", up.url("/bad-scheme"))), std::runtime_error);
    CcHttpClient client(up.url(""), std::make_shared<PortusCcTransport>(), 5000);
    const auto outcome = client.request("GET", "/loop/0");
    REQUIRE(std::holds_alternative<UnknownOutcome>(outcome));
    CHECK(std::get<UnknownOutcome>(outcome).reason == "Cc 通信エラー (unclassified)");
  }

  TEST_CASE("a redirect without Location is returned as the response (Portus does not read its body)") {
    Upstream up;
    PortusCcTransport t;
    const auto res = t.send(req("GET", up.url("/no-location")));
    CHECK(res.status == 302);
    CHECK(res.body.empty());
  }

  TEST_CASE("a cross-origin redirect drops authorization, a same-origin one keeps it") {
    Upstream a;
    Upstream b;
    PortusCcTransport t;
    CHECK(t.send(req("GET", a.url("/to?u=" + b.url("/target")))).status == 200);
    CHECK(t.send(req("GET", a.url("/to?u=" + a.url("/target")))).status == 200);
    REQUIRE(b.seen().size() == 1);
    CHECK(b.seen()[0].authorization.empty());
    CHECK(b.seen()[0].method == "GET");
    REQUIRE(a.seen().size() == 1);
    CHECK(a.seen()[0].authorization == "Bearer secret");
  }
}

TEST_SUITE("resolveRedirectUrl") {
  TEST_CASE("resolves references like new URL(location, base)") {
    const std::string base = "http://cc.local:8080/v1/spawn/abc?q=1";
    CHECK(resolveRedirectUrl(base, "/x/y") == "http://cc.local:8080/x/y");
    CHECK(resolveRedirectUrl(base, "next") == "http://cc.local:8080/v1/spawn/next");
    CHECK(resolveRedirectUrl(base, "../up?z=2#frag") == "http://cc.local:8080/v1/up?z=2");
    CHECK(resolveRedirectUrl(base, "?only") == "http://cc.local:8080/v1/spawn/abc?only");
    CHECK(resolveRedirectUrl(base, "#f") == "http://cc.local:8080/v1/spawn/abc?q=1");
    CHECK(resolveRedirectUrl(base, "//other.host/p") == "http://other.host/p");
    CHECK(resolveRedirectUrl(base, "https://secure.host") == "https://secure.host/");
    CHECK(resolveRedirectUrl(base, "HTTP://Up.Case/a/./b/../c") == "http://up.case/a/c");
    CHECK(resolveRedirectUrl(base, "  /trim\t me ") == "http://cc.local:8080/trim%20me");
    CHECK(resolveRedirectUrl(base, "\\\\back\\slash") == "http://back/slash");
    CHECK(resolveRedirectUrl(base, "/%2e%2E/a/%2e") == "http://cc.local:8080/a/");
    CHECK(resolveRedirectUrl(base, "/日本") == "http://cc.local:8080/%E6%97%A5%E6%9C%AC");
    CHECK(resolveRedirectUrl(base, "ftp://x/") == std::nullopt);
    CHECK(resolveRedirectUrl(base, "javascript:alert(1)") == std::nullopt);
  }
}
