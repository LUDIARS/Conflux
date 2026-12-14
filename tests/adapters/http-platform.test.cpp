// C++-only tests for the transport-neutral HTTP pieces whose TS behaviour came from the JS
// runtime (URLSearchParams, new URL, JSON.parse/stringify, decodeURIComponent, RegExp) and was
// exercised only through createApp in the TS http-app test.
#include <doctest/doctest.h>

#include "adapters/http/http-types.hpp"
#include "adapters/http/request-parsing.hpp"
#include "adapters/http/responses.hpp"
#include "adapters/http/router.hpp"
#include "adapters/js-semantics.hpp"
#include "shared/js-number.hpp"
#include "shared/text.hpp"

using namespace conflux;
using namespace conflux::adapters;
using namespace conflux::adapters::http;

namespace {

HttpRequest req(const std::string& method, const std::string& target, std::string body = "", Headers headers = {}) {
  auto t = parseRequestTarget(target);
  HttpRequest r;
  r.method = method;
  r.path = t.path;
  r.query = t.query;
  r.headers = std::move(headers);
  r.body = std::move(body);
  return r;
}

}  // namespace

TEST_SUITE("router") {
  Router echoRouter() {
    Router router;
    router.add("GET", "/projects/:code/variants/:id", [](const HttpRequest&, const RouteParams& p) {
      return jsonResponse(200, Json{{"code", p.at("code")}, {"id", p.at("id")}});
    });
    router.add("POST", "/projects/:code/tides", [](const HttpRequest& r, const RouteParams&) {
      const Json b = readJson(r);
      return jsonResponse(201, Json{{"slug", str(b, "slug")}});
    });
    return router;
  }

  TEST_CASE("matches by method and exact segment count, decoding parameters") {
    const Router router = echoRouter();
    const auto ok = router.handle(req("GET", "/projects/K%20D/variants/%E9%80%9F?x=1"));
    CHECK(ok.status == 200);
    CHECK(ok.body == R"({"code":"K D","id":"速"})");
    CHECK(router.handle(req("GET", "//projects/KD//variants/v1/")).status == 200);  // empty segments are ignored
    CHECK(router.handle(req("GET", "/projects/KD/variants")).body == R"({"error":"not_found"})");
    CHECK(router.handle(req("GET", "/projects/KD/variants")).status == 404);
    CHECK(router.handle(req("DELETE", "/projects/KD/variants/v1")).status == 404);
  }

  TEST_CASE("bad JSON is a 400 with the TS messages") {
    const Router router = echoRouter();
    const auto bad = router.handle(req("POST", "/projects/KD/tides", "{"));
    CHECK(bad.status == 400);
    CHECK(bad.body == R"({"error":"bad_request","message":"invalid JSON body"})");
    CHECK(router.handle(req("POST", "/projects/KD/tides", "[]")).body == R"({"error":"bad_request","message":"JSON object expected"})");
    CHECK(router.handle(req("POST", "/projects/KD/tides", "null")).body == R"({"error":"bad_request","message":"JSON object expected"})");
    CHECK(router.handle(req("POST", "/projects/KD/tides", "")).body == R"({"error":"bad_request","message":"slug must be a string"})");
    CHECK(router.handle(req("POST", "/projects/KD/tides", "\xEF\xBB\xBF{}")).status == 400);
    CHECK(router.handle(req("POST", "/projects/KD/tides", R"({"slug":"rush"})")).status == 201);
  }

  TEST_CASE("a malformed escape in a parameter propagates (the transport answers 500)") {
    const Router router = echoRouter();
    CHECK_THROWS_AS(router.handle(req("GET", "/projects/%E0%A4%A/variants/v")), UriError);
    CHECK_THROWS_AS(router.handle(req("GET", "/projects/%C0%80/variants/v")), UriError);
  }

  TEST_CASE("query names are opt-in per route; a declared name given twice is a 400") {
    Router router;
    auto seen = [](const HttpRequest& r, const RouteParams&) {
      Json q = Json::array();
      for (const auto& [k, v] : r.query.entries()) q.push_back(Json::array({k, v}));
      return jsonResponse(200, q);
    };
    router.add("GET", "/declared", seen, {"limit", "min_score"});
    router.add("GET", "/none", seen);
    CHECK(router.handle(req("GET", "/declared?min_score=3&x=1&limit=2")).body == R"([["limit","2"],["min_score","3"]])");
    CHECK(router.handle(req("GET", "/declared")).body == "[]");
    CHECK(router.handle(req("GET", "/none?limit=2")).body == "[]");
    const auto dup = router.handle(req("GET", "/declared?limit=1&limit=2"));
    CHECK(dup.status == 400);
    CHECK(dup.body == R"({"error":"bad_request","message":"duplicate query parameter: limit"})");
    // Repeats of an undeclared name are not the route's concern.
    CHECK(router.handle(req("GET", "/declared?x=1&x=2")).status == 200);
  }
}

TEST_SUITE("request target and query") {
  TEST_CASE("path is the URL pathname") {
    CHECK(parseRequestTarget("/a/b?x=1#frag").path == "/a/b");
    CHECK(parseRequestTarget("/a/../b/./c").path == "/b/c");
    CHECK(parseRequestTarget("/a/%2E%2e/b").path == "/b");
    CHECK(parseRequestTarget("/a/..").path == "/");
    CHECK(parseRequestTarget("/a/.").path == "/a/");
    CHECK(parseRequestTarget("/a\\b").path == "/a/b");
    CHECK(parseRequestTarget("/a b/\"x\"/{y}").path == "/a%20b/%22x%22/%7By%7D");
    CHECK(parseRequestTarget("/速").path == "/%E9%80%9F");
    CHECK(parseRequestTarget("http://evil.test:80/health?x").path == "/health");
    CHECK(parseRequestTarget("").path == "/");
    CHECK(parseRequestTarget("*").path == "/*");
  }

  TEST_CASE("query follows URLSearchParams") {
    const auto q = parseRequestTarget("/p?variant=v+1&tab=%E5%AF%BE%E8%A9%B1&empty=&flag&variant=v2&bad=%zz&&=x").query;
    CHECK(q.get("variant") == std::optional<std::string>("v 1"));
    CHECK(q.getAll("variant") == std::vector<std::string>{"v 1", "v2"});
    CHECK(q.get("tab") == std::optional<std::string>("対話"));
    CHECK(q.get("empty") == std::optional<std::string>(""));
    CHECK(q.get("flag") == std::optional<std::string>(""));
    CHECK(q.get("bad") == std::optional<std::string>("%zz"));
    CHECK(q.get("") == std::optional<std::string>("x"));
    CHECK_FALSE(q.get("missing").has_value());
    CHECK(UrlSearchParams("a=%FF").get("a") == std::optional<std::string>("\xEF\xBF\xBD"));
  }

  TEST_CASE("serialisation matches URLSearchParams#toString") {
    UrlSearchParams p;
    p.set("variant", "v 1");
    p.set("error", "変更できません: a&b=c*~'");
    CHECK(p.toString() == "variant=v+1&error=%E5%A4%89%E6%9B%B4%E3%81%A7%E3%81%8D%E3%81%BE%E3%81%9B%E3%82%93%3A+a%26b%3Dc*%7E%27");
    p.set("variant", "x");
    CHECK(p.toString().rfind("variant=x&error=", 0) == 0);
  }

  TEST_CASE("headers merge like IncomingMessage#headers") {
    const auto h = mergeRequestHeaders({{"Host", "a:1"}, {"HOST", "b:2"}, {"Accept", "x"}, {"accept", "y"}, {"Cookie", "a=1"}, {"cookie", "b=2"},
                                        {"Authorization", "Bearer 1"}, {"authorization", "Bearer 2"}});
    CHECK(h.at("host") == "a:1");
    CHECK(h.at("accept") == "x, y");
    CHECK(h.at("cookie") == "a=1; b=2");
    CHECK(h.at("authorization") == "Bearer 1");
  }
}

TEST_SUITE("request parsing") {
  TEST_CASE("field readers") {
    const Json b = Json::parse(R"({"s":"x","e":"","n":null,"num":1,"list":["a","b"],"badList":["a",1],"scores":{"fun":4,"pace":2.5},"badScores":{"fun":"4"}})");
    CHECK(str(b, "s") == "x");
    CHECK_THROWS_WITH_AS(str(b, "num"), "num must be a string", BadRequestError);
    CHECK_FALSE(optStr(b, "e").has_value());
    CHECK_FALSE(optStr(b, "n").has_value());
    CHECK_FALSE(optStr(b, "missing").has_value());
    CHECK_THROWS_WITH(optStr(b, "num"), "num must be a string");
    CHECK(strList(b, "list") == std::vector<std::string>{"a", "b"});
    CHECK(strList(b, "missing").empty());
    CHECK_THROWS_WITH(strList(b, "badList"), "badList must be a string array");
    CHECK((numberRecord(b, "scores") == JsRecord<double>{{"fun", 4}, {"pace", 2.5}}));
    CHECK_FALSE(numberRecord(b, "missing").has_value());
    CHECK_THROWS_WITH(numberRecord(b, "badScores"), "badScores.fun must be a number");
    CHECK_THROWS_WITH(numberRecord(b, "list"), "list must be an object");
  }

  TEST_CASE("forms and rule lines") {
    HttpRequest r;
    r.body = "slug=rush&title=%E9%80%9F%E6%94%BB&concept=a+b";
    const auto f = readForm(r);
    CHECK(formValue(f, "title") == "速攻");
    CHECK(formValue(f, "concept") == "a b");
    CHECK(formValue(f, "missing").empty());
    const auto lines = parseRuleLines("hp: 10\r\n\n  speed :fast: very \nflag\r\n   \n");
    REQUIRE(lines.size() == 3);
    CHECK(lines[0].key == "hp");
    CHECK(lines[0].text == "10");
    CHECK(lines[1].key == "speed");
    CHECK(lines[1].text == "fast: very");
    CHECK(lines[2].key == "flag");
    CHECK(lines[2].text.empty());
  }

  TEST_CASE("bearer token follows /^Bearer\\s+(.+)$/i") {
    auto token = [](std::optional<std::string> h) {
      HttpRequest r;
      if (h) r.headers["authorization"] = *h;
      return bearerToken(r);
    };
    CHECK(token("Bearer abc") == std::optional<std::string>("abc"));
    CHECK(token("bearer \t abc def") == std::optional<std::string>("abc def"));
    CHECK(token("Bearer    ") == std::optional<std::string>(" "));
    CHECK_FALSE(token("Bearer ").has_value());
    CHECK_FALSE(token("Bearerabc").has_value());
    CHECK_FALSE(token("Basic abc").has_value());
    CHECK_FALSE(token(std::nullopt).has_value());
  }
}

TEST_SUITE("responses") {
  TEST_CASE("helpers and status mapping") {
    CHECK(htmlResponse(200, "<p>").headers.at("content-type") == "text/html; charset=utf-8");
    const auto r = redirect("/projects/KD");
    CHECK(r.status == 303);
    CHECK(r.headers == Headers{{"location", "/projects/KD"}});
    CHECK(r.body.empty());
    CHECK(jsonResponse(200, Json{{"t", "速\n\"\x01"}}).body == "{\"t\":\"速\\n\\\"\\u0001\"}");
    CHECK(statusOf(fail("unauthenticated", "")) == 401);
    CHECK(statusOf(fail("invalid_query", "")) == 400);
    CHECK(statusOf(fail("conflux_flow_not_enabled", "")) == 403);
    CHECK(statusOf(fail("variant_not_found", "")) == 404);
    CHECK(statusOf(fail("tide_closed", "")) == 409);
    CHECK(statusOf(fail("identity_unavailable", "")) == 503);
    CHECK(statusOf(fail("invalid_slug", "")) == 422);
    const Result<std::string> bad = fail("duplicate_tide", "既にあります");
    CHECK(resultResponse(bad).status == 409);
    CHECK(resultResponse(bad).body == R"({"error":"duplicate_tide","message":"既にあります"})");
    CHECK(resultResponse(Result<std::string>(std::string("ok")), 201).body == "\"ok\"");
    CHECK(resultResponse(Result<Unit>(Unit{})).body.empty());
  }
}

TEST_SUITE("js semantics") {
  TEST_CASE("Number(), trim, UTF-16 lengths, URI components") {
    CHECK(jsStringToNumber("") == 0);
    CHECK(jsStringToNumber(" 12 ") == 12);
    CHECK(jsStringToNumber("1.5e1") == 15);
    CHECK(jsStringToNumber(".5") == 0.5);
    CHECK(jsStringToNumber("5.") == 5);
    CHECK(jsStringToNumber("-0x10") != jsStringToNumber("-0x10"));  // NaN
    CHECK(jsStringToNumber("0b101") == 5);
    CHECK(jsStringToNumber("1e") != jsStringToNumber("1e"));
    CHECK(jsStringToNumber("Infinity") > 1e308);
    CHECK(jsTrim("\xE3\x80\x80 a b\xC2\xA0\n") == "a b");
    CHECK(utf16Length("a速😀") == 4);
    CHECK(utf16Prefix("ab😀c", 3) == "ab");
    CHECK(utf16Prefix("ab😀c", 4) == "ab😀");
    CHECK(encodeURIComponent("a b/速!'()*~") == "a%20b%2F%E9%80%9F!'()*~");
    CHECK(decodeURIComponent("a%20b%2F%E9%80%9F+") == "a b/速+");
    CHECK_THROWS_AS(decodeURIComponent("%"), UriError);
    CHECK_THROWS_AS(decodeURIComponent("%ED%A0%80"), UriError);
    CHECK(decodeUtf8Lossy("a\xF0\x9F\x98") == "a\xEF\xBF\xBD");
    CHECK(decodeUtf8Lossy("\xEF\xBB\xBFx", true) == "x");
  }

  TEST_CASE("raw config bytes: invalid UTF-8 reads as U+FFFD, one code unit per byte") {
    // Env values reach the adapters undecoded. An overlong space is not whitespace, an encoded
    // surrogate is three units, and different invalid bytes still compare unequal.
    CHECK(jsTrim("\xC0\xA0x\xC0\xA0") == "\xC0\xA0x\xC0\xA0");
    CHECK(utf16Length("\xED\xA0\x80") == 3);
    CHECK(utf16Length("\xF5\x80\x80\x80") == 4);
    CHECK(utf16Compare("\xFF", "\xFE") > 0);
    CHECK(utf16Compare("a\xFF", "a\xFF") == 0);
  }
}
