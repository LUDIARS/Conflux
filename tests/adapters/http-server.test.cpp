// Real-socket tests for the Portus-backed listener (src/adapters/http/http-server.hpp), the
// C++ replacement of node-server.ts, plus the hook-auth.test.ts cases
// `node server hook intake without a token` (with a minimal router instead of createApp).
#include <doctest/doctest.h>

#include <atomic>
#include <chrono>
#include <mutex>
#include <string>
#include <thread>

#include "adapters/config/load-config.hpp"
#include "adapters/http/health.hpp"
#include "adapters/http/hook-auth.hpp"
#include "adapters/http/http-server.hpp"
#include "adapters/http/responses.hpp"
#include "portus/http_message.hpp"
#include "portus/socket.hpp"

using namespace conflux;
using namespace conflux::adapters;
using namespace conflux::adapters::http;

namespace {

const config::Env BASE_ENV{{"CONFLUX_DATA_DIR", "data"},
                           {"CONFLUX_HOST", "127.0.0.1"},
                           {"CONFLUX_PORT", "4350"},
                           {"CONFLUX_CC_TIMEOUT_MS", "5000"},
                           {"CONCORDIA_URL", "http://localhost:11111"}};

/** Host / Origin values are those of the configured port (4350), whatever port the test binds. */
const std::string HOST = "127.0.0.1:4350";

struct RawResponse {
  int status = 0;
  portus::Headers headers;
  std::string body;
};

/** One exchange over a fresh connection: writes `bytes`, reads until the server closes. */
RawResponse roundTrip(int port, const std::string& bytes, const std::string& address = "127.0.0.1") {
  const portus::socket_t fd = portus::connect_tcp(address, port, 5000);
  std::size_t sent = 0;
  while (sent < bytes.size()) {
    const long n = portus::socket_send(fd, bytes.data() + sent, bytes.size() - sent);
    if (n > 0) {
      sent += static_cast<std::size_t>(n);
    } else if (n < 0 && portus::last_error_would_block()) {
      if (portus::wait_socket(fd, portus::kWrite, 5000) == 0) break;
    } else {
      break;  // the server answered early and closed
    }
  }
  std::string in;
  const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
  char buf[16384];
  while (std::chrono::steady_clock::now() < deadline) {
    const long n = portus::socket_recv(fd, buf, sizeof buf);
    if (n > 0) {
      in.append(buf, static_cast<std::size_t>(n));
    } else if (n < 0 && portus::last_error_would_block()) {
      portus::wait_socket(fd, portus::kRead, 200);
    } else {
      break;
    }
  }
  portus::close_socket(fd);
  RawResponse out;
  portus::ResponseHead head;
  std::size_t consumed = 0;
  if (portus::parse_response_head(in, 64 * 1024, head, consumed) == portus::ParseResult::Ok) {
    out.status = head.status;
    out.headers = head.headers;
    out.body = in.substr(consumed);
  }
  return out;
}

std::string request(const std::string& method, const std::string& target, const std::string& headers = "Host: " + HOST + "\r\n",
                    const std::string& body = "") {
  std::string out = method + " " + target + " HTTP/1.1\r\n" + headers + "Connection: close\r\n";
  if (!body.empty() || method == "POST" || method == "PUT") out += "Content-Length: " + std::to_string(body.size()) + "\r\n";
  return out + "\r\n" + body;
}

Json bodyJson(const RawResponse& r) { return Json::parse(r.body); }

struct Recorded {
  std::mutex mu;
  std::vector<std::string> errors;
  void add(const std::exception_ptr& e) {
    std::lock_guard<std::mutex> lock(mu);
    errors.push_back(describeError(e));
  }
  std::vector<std::string> list() {
    std::lock_guard<std::mutex> lock(mu);
    return errors;
  }
};

Router testRouter(const config::ConfluxConfig& config) {
  Router router;
  registerHealthRoute(router, describeHealth(config, "2026-12-13T00:00:00.000Z"));
  auto echo = [](const HttpRequest& req, const RouteParams& p) {
    Json query = Json::array();
    for (const auto& [k, v] : req.query.entries()) query.push_back(Json::array({k, v}));
    return jsonResponse(200, Json{{"method", req.method},
                                  {"path", req.path},
                                  {"rest", p.count("rest") ? Json(p.at("rest")) : Json(nullptr)},
                                  {"query", query},
                                  {"body", req.body},
                                  {"remoteAddress", req.remoteAddress ? Json(*req.remoteAddress) : Json(nullptr)},
                                  {"accept", req.header("accept") ? Json(*req.header("accept")) : Json(nullptr)}});
  };
  router.add("GET", "/echo/:rest", echo);
  router.add("POST", "/echo/:rest", echo);
  router.add("PUT", "/echo/:rest", echo);
  router.add("GET", "/boom", [](const HttpRequest&, const RouteParams&) -> HttpResponse { throw std::runtime_error("kaboom"); });
  router.add("GET", "/bad-header", [](const HttpRequest&, const RouteParams&) {
    return HttpResponse{200, {{"x-bad", "a\r\nx-injected: 1"}}, "ok"};
  });
  router.add("GET", "/slow", [](const HttpRequest&, const RouteParams&) {
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    return jsonResponse(200, Json{{"slow", true}});
  });
  return router;
}

struct Fixture {
  config::ConfluxConfig config = config::loadConfig(BASE_ENV);
  Recorded recorded;
  HttpServer server{testRouter(config), config.access, [this](std::exception_ptr e) { recorded.add(e); }};
  int port = server.start(0, "127.0.0.1");
};

}  // namespace

TEST_SUITE("http server (Portus)") {
  TEST_CASE("serves the health route on an ephemeral port") {
    Fixture f;
    CHECK(f.port > 0);
    const auto res = roundTrip(f.port, request("GET", "/health"));
    CHECK(res.status == 200);
    CHECK(res.headers.get("content-type") == "application/json; charset=utf-8");
    CHECK(bodyJson(res)["service"] == "conflux");
    CHECK(bodyJson(res)["status"] == "alive");
  }

  TEST_CASE("unknown routes get the conflux JSON 404, at any depth and for every served method") {
    Fixture f;
    for (const std::string target : {"/nope", "/", "/a/b/c/d/e/f/g/h/i/j/k/l", "/health?x=1"}) {
      CAPTURE(target);
      const auto res = roundTrip(f.port, request("GET", target));
      if (target == "/health?x=1") {
        CHECK(res.status == 200);
        continue;
      }
      CHECK(res.status == 404);
      CHECK(bodyJson(res) == Json{{"error", "not_found"}});
    }
    for (const char* method : {"POST", "PUT", "PATCH", "DELETE", "OPTIONS", "TRACE"}) {
      CAPTURE(method);
      const auto res = roundTrip(f.port, request(method, "/health"));
      CHECK(res.status == 404);
      CHECK(bodyJson(res) == Json{{"error", "not_found"}});
    }
  }

  TEST_CASE("HEAD is routed as HEAD (no GET fallback, like node + the conflux Router) and carries no body") {
    Fixture f;
    const auto res = roundTrip(f.port, request("HEAD", "/health"));
    CHECK(res.status == 404);
    CHECK(res.body.empty());
  }

  TEST_CASE("Host guard: unknown Host and a Host with the wrong port are 403 before routing") {
    Fixture f;
    for (const std::string host : {"evil.example", "127.0.0.1:1", "rebind.evil.test"}) {
      CAPTURE(host);
      const auto res = roundTrip(f.port, request("GET", "/health", "Host: " + host + "\r\n"));
      CHECK(res.status == 403);
      CHECK(bodyJson(res) == Json{{"error", "host_not_allowed"}});
    }
    CHECK(roundTrip(f.port, request("GET", "/health", "Host: localhost:4350\r\n")).status == 200);
    CHECK(roundTrip(f.port, request("GET", "/health", "Host: [::1]:4350\r\n")).status == 200);
    // An unknown Host is refused even for unknown paths (admission runs first).
    CHECK(roundTrip(f.port, request("GET", "/nope", "Host: evil.example\r\n")).status == 403);
  }

  TEST_CASE("Origin guard: only the exact allowed origins pass") {
    Fixture f;
    CHECK(roundTrip(f.port, request("GET", "/health", "Host: " + HOST + "\r\nOrigin: http://127.0.0.1:4350\r\n")).status == 200);
    const auto res = roundTrip(f.port, request("POST", "/echo/x", "Host: " + HOST + "\r\nOrigin: https://evil.test\r\n", "{}"));
    CHECK(res.status == 403);
    CHECK(bodyJson(res) == Json{{"error", "origin_not_allowed"}});
  }

  TEST_CASE("missing Host header: 400 with an empty body, like node's HTTP/1.1 parser") {
    Fixture f;
    const auto res = roundTrip(f.port, request("GET", "/health", ""));
    CHECK(res.status == 400);
    CHECK(res.body.empty());
  }

  TEST_CASE("the raw path and URLSearchParams semantics reach the handler") {
    Fixture f;
    const auto res = roundTrip(f.port, request("GET", "/echo/a%20b?x=1+2&y=%E3%81%82&z&w=%ff&p=a%2Bb&e="));
    REQUIRE(res.status == 200);
    const Json j = bodyJson(res);
    CHECK(j["path"] == "/echo/a%20b");
    CHECK(j["rest"] == "a b");
    CHECK(j["query"] == Json::array({Json::array({"x", "1 2"}), Json::array({"y", "あ"}), Json::array({"z", ""}), Json::array({"w", "\xEF\xBF\xBD"}),
                                     Json::array({"p", "a+b"}), Json::array({"e", ""})}));
    CHECK(j["remoteAddress"] == "127.0.0.1");
    // Dot segments are resolved as new URL() does.
    CHECK(bodyJson(roundTrip(f.port, request("GET", "/x/../echo/./q")))["path"] == "/echo/q");
  }

  TEST_CASE("known query losses through Portus: duplicate names keep the last value, body names are dropped") {
    Fixture f;
    const Json dup = bodyJson(roundTrip(f.port, request("GET", "/echo/x?a=1&b=2&a=3")));
    CHECK(dup["query"] == Json::array({Json::array({"a", "3"}), Json::array({"b", "2"})}));  // node: a=1, b=2, a=3
    const auto post = roundTrip(f.port, request("POST", "/echo/x?q=1&name=fromQuery", "Host: " + HOST + "\r\nContent-Type: application/json\r\n",
                                               R"({"name":"fromBody","n":2})"));
    REQUIRE(post.status == 200);
    CHECK(bodyJson(post)["query"] == Json::array({Json::array({"q", "1"})}));
    CHECK(bodyJson(post)["body"] == R"({"name":"fromBody","n":2})");
  }

  TEST_CASE("request bodies are decoded as UTF-8 with U+FFFD for invalid bytes") {
    Fixture f;
    const auto res = roundTrip(f.port, request("POST", "/echo/x", "Host: " + HOST + "\r\n", "ok\xff"));
    REQUIRE(res.status == 200);
    CHECK(bodyJson(res)["body"] == "ok\xEF\xBF\xBD");
  }

  TEST_CASE("a body over 1,000,000 bytes is 413 payload_too_large, after the Host guard") {
    Fixture f;
    const std::string big = "{\"name\":\"" + std::string(1'000'100, 'x') + "\"}";
    const auto res = roundTrip(f.port, request("PUT", "/echo/x", "Host: " + HOST + "\r\n", big));
    CHECK(res.status == 413);
    CHECK(res.headers.get("content-type") == "application/json; charset=utf-8");
    CHECK(bodyJson(res) == Json{{"error", "payload_too_large"}});
    CHECK(roundTrip(f.port, request("PUT", "/echo/x", "Host: evil.example\r\n", big)).status == 403);
    // Exactly the limit is accepted.
    CHECK(roundTrip(f.port, request("PUT", "/echo/x", "Host: " + HOST + "\r\n", std::string(1'000'000, 'x'))).status == 200);
  }

  TEST_CASE("a Content-Length over the transport limit is refused by Portus itself (413, text body)") {
    Fixture f;
    const auto res = roundTrip(f.port, "PUT /echo/x HTTP/1.1\r\nHost: " + HOST + "\r\nContent-Length: 50000000\r\nConnection: close\r\n\r\n");
    CHECK(res.status == 413);
    CHECK(res.body == "payload too large.");
  }

  TEST_CASE("a handler exception is reported to onError and answered 500 internal_error") {
    Fixture f;
    const auto res = roundTrip(f.port, request("GET", "/boom"));
    CHECK(res.status == 500);
    CHECK(res.headers.get("content-type") == "application/json; charset=utf-8");
    CHECK(bodyJson(res) == Json{{"error", "internal_error"}});
    REQUIRE(f.recorded.list().size() == 1);
    CHECK(f.recorded.list()[0] == "kaboom");
  }

  TEST_CASE("a response node could not write (CR/LF in a header) is onError + 500 too") {
    Fixture f;
    const auto res = roundTrip(f.port, request("GET", "/bad-header"));
    CHECK(res.status == 500);
    CHECK(bodyJson(res) == Json{{"error", "internal_error"}});
    CHECK_FALSE(res.headers.find("x-injected"));
    CHECK(f.recorded.list().size() == 1);
  }

  TEST_CASE("Portus answers a malformed %-escape in the path itself (text 404, documented loss)") {
    Fixture f;
    const auto res = roundTrip(f.port, request("GET", "/echo/%zz"));
    CHECK(res.status == 404);
    CHECK(res.body == "not found.");
  }

  TEST_CASE("stop() lets an in-flight request finish, then refuses connections; it is idempotent") {
    Fixture f;
    RawResponse slow;
    std::thread client([&] { slow = roundTrip(f.port, request("GET", "/slow")); });
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    CHECK(f.server.running());
    f.server.stop();
    client.join();
    CHECK(slow.status == 200);
    CHECK(bodyJson(slow) == Json{{"slow", true}});
    CHECK_FALSE(f.server.running());
    CHECK_THROWS(portus::connect_tcp("127.0.0.1", f.port, 1000));
    f.server.stop();
    CHECK_THROWS_AS(f.server.start(0), std::logic_error);
  }

  TEST_CASE("listens on IPv6 loopback and reports ::1 as the peer") {
    config::ConfluxConfig config = config::loadConfig(BASE_ENV);
    HttpServer server(testRouter(config), config.access, [](std::exception_ptr) {});
    int port = 0;
    try {
      port = server.start(0, "::1");
    } catch (const std::exception& e) {
      MESSAGE("IPv6 loopback unavailable here: " << std::string(e.what()));
      return;
    }
    const auto res = roundTrip(port, request("GET", "/echo/v6", "Host: [::1]:4350\r\n"), "::1");
    REQUIRE(res.status == 200);
    CHECK(bodyJson(res)["remoteAddress"] == "::1");
  }
}

// ---- hook-auth.test.ts: node server hook intake without a token ----
// createApp and the proposal use case are not ported yet: the route below runs the same
// checkHookToken as the hook routes and answers 201 when admitted, so the transport, Host /
// Origin guard and loopback detection are what is exercised.

namespace {

const std::string PROPOSAL = R"({"projectCode":"KD","proposalId":"gen5-1","title":"Gen5","summary":"from Concordia","origin":"ai","evidence":[]})";

template <class Run>
void withHookServer(const std::string& mode, Run run) {
  auto env = BASE_ENV;
  env["CONFLUX_MODE"] = mode;
  const config::ConfluxConfig config = config::loadConfig(env);
  Router router;
  const HookAccess access{std::nullopt, config.mode};
  router.add("POST", "/api/hooks/proposals", [access](const HttpRequest& req, const RouteParams&) {
    if (auto refusal = checkHookToken(req, access)) return *refusal;
    return jsonResponse(201, Json::parse(req.body));
  });
  HttpServer server(std::move(router), config.access, [](std::exception_ptr) {});
  run(server.start(0, "127.0.0.1"));
}

int postProposal(int port, const std::string& extraHeaders) {
  return roundTrip(port, request("POST", "/api/hooks/proposals", "Content-Type: application/json\r\n" + extraHeaders, PROPOSAL)).status;
}

}  // namespace

TEST_SUITE("node server hook intake without a token") {
  TEST_CASE("solo: accepts a loopback proposal with no token while the Host / Origin guard still applies") {
    withHookServer("solo", [](int port) {
      CHECK(postProposal(port, "Host: 127.0.0.1:4350\r\n") == 201);
      CHECK(postProposal(port, "Host: 127.0.0.1:4350\r\nAuthorization: Bearer stray\r\n") == 401);
      CHECK(postProposal(port, "Host: rebind.evil.test\r\n") == 403);
      CHECK(postProposal(port, "Host: 127.0.0.1:4350\r\nOrigin: https://evil.test\r\n") == 403);
    });
  }

  TEST_CASE("org: refuses the same loopback proposal with 503") {
    withHookServer("org", [](int port) { CHECK(postProposal(port, "Host: 127.0.0.1:4350\r\n") == 503); });
  }
}
