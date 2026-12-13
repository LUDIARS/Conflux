// Port of tests/adapters/cc-gateways.test.ts. The TS tests passed a fake fetchImpl; here a fake
// CcTransport records each request (URL, method, headers, body) and answers it. Generic client
// classification lives in cc-http-client.test.cpp; these cases cover the gateways themselves.
#include <doctest/doctest.h>

#include <functional>
#include <memory>
#include <mutex>

#include "adapters/cc/cc-build-trigger-gateway.hpp"
#include "adapters/cc/cc-harness-gateway.hpp"
#include "adapters/cc/cc-http-client.hpp"
#include "adapters/cc/cc-identity-gateway.hpp"
#include "adapters/cc/cc-management-events-gateway.hpp"
#include "adapters/cc/cc-project-registry.hpp"
#include "adapters/cc/cc-spawn-gateway.hpp"
#include "adapters/deploy/unconfigured-deploy-gateway.hpp"

using namespace conflux;
using namespace conflux::adapters::cc;
namespace pw = conflux::project_workspaces;
namespace ir = conflux::implementation_requests;
namespace pr = conflux::playable_results;
namespace mf = conflux::cc_management_feed;
using Headers = std::vector<std::pair<std::string, std::string>>;

namespace {

/** A scripted answer: a response (`body` nullopt = empty text) or a thrown transport error. */
struct Reply {
  int status = 0;
  std::optional<Json> body;
  std::optional<CcTransportError> error;
};

Reply status(int s) { return Reply{s, std::nullopt, std::nullopt}; }
Reply reply(int s, Json body) { return Reply{s, std::move(body), std::nullopt}; }
Reply refused() { return Reply{0, std::nullopt, CcTransportError::connection("ECONNREFUSED")}; }

class FakeTransport : public CcTransport {
 public:
  explicit FakeTransport(std::function<Reply(const TransportRequest&)> respond) : respond_(std::move(respond)) {}
  TransportResponse send(const TransportRequest& request) override {
    {
      std::lock_guard lock(mu_);
      sent.push_back(request);
    }
    const Reply r = respond_(request);
    if (r.error) throw *r.error;
    return TransportResponse{r.status, r.body ? r.body->dump() : std::string()};
  }
  std::vector<TransportRequest> sent;

 private:
  std::mutex mu_;
  std::function<Reply(const TransportRequest&)> respond_;
};

struct Fake {
  std::shared_ptr<const CcHttpClient> client;
  std::shared_ptr<FakeTransport> transport;
  const std::vector<TransportRequest>& sent() const { return transport->sent; }
};

Fake client(std::function<Reply(const TransportRequest&)> respond) {
  auto t = std::make_shared<FakeTransport>(std::move(respond));
  return Fake{std::make_shared<const CcHttpClient>("http://cc.test/", t, 1000), t};
}

Fake always(Reply r) {
  return client([r](const TransportRequest&) { return r; });
}

Json bodyOf(const TransportRequest& request) { return Json::parse(request.body.value_or("{}")); }

const Headers JSON_POST_HEADERS{{"accept", "application/json"}, {"content-type", "application/json; charset=utf-8"}};

const flow_isolation::FlowSelection selection{"KD", "rush", "combo", "evolution/rush/combo/main", "feature/rush/combo/x"};
const Json selectionJson{{"projectCode", "KD"},
                         {"tide", "rush"},
                         {"variant", "combo"},
                         {"baseBranch", "evolution/rush/combo/main"},
                         {"workBranch", "feature/rush/combo/x"}};

ir::SpawnPayload spawnPayload() {
  ir::SpawnPayload p;
  p.idempotencyKey = "k";
  p.ccProjectCode = "KD";
  p.destination = ir::SpawnDestinationRef{pw::SpawnDestinationKind::Discord, {}};
  p.selection = selection;
  p.title = "t";
  p.brief = "b";
  p.requestedBy = "r";
  return p;
}

pr::BuildRequestPayload buildPayload() { return pr::BuildRequestPayload{"k", "KD", "a", "b", "c", std::nullopt, {}}; }

template <class Alt, class V>
const Alt& as(const V& v) {
  REQUIRE(std::holds_alternative<Alt>(v));
  return std::get<Alt>(v);
}

}  // namespace

TEST_SUITE("harness gateway") {
  TEST_CASE("posts the PR #1893 contract body") {
    auto c = always(reply(200, Json{{"ok", true}}));
    const auto r = HttpCcHarnessGateway(c.client).select("sess-1", selection);
    CHECK(std::holds_alternative<Accepted<AcceptedTrue>>(r));
    REQUIRE(c.sent().size() == 1);
    const auto& s = c.sent()[0];
    CHECK(s.url == "http://cc.test" + std::string(HARNESS_SELECT_PATH));
    CHECK(s.url == "http://cc.test/v1/harness/conflux/select");
    CHECK(s.method == "POST");
    CHECK(s.headers == JSON_POST_HEADERS);
    CHECK(bodyOf(s) == Json{{"session_id", "sess-1"}, {"selection", selectionJson}});
    // Key order of JSON.stringify in the TS object literal.
    CHECK(*s.body ==
          R"({"session_id":"sess-1","selection":{"projectCode":"KD","tide":"rush","variant":"combo","baseBranch":"evolution/rush/combo/main","workBranch":"feature/rush/combo/x"}})");
  }

  TEST_CASE("404 and connection refusal are not_connected; 5xx is unknown; 4xx rejected") {
    CHECK(std::holds_alternative<NotConnected>(HttpCcHarnessGateway(always(status(404)).client).select("s", selection)));
    CHECK(std::holds_alternative<NotConnected>(HttpCcHarnessGateway(always(refused()).client).select("s", selection)));
    CHECK(std::holds_alternative<UnknownOutcome>(HttpCcHarnessGateway(always(status(503)).client).select("s", selection)));
    const auto rejected = HttpCcHarnessGateway(always(reply(409, Json{{"error", "mismatch"}})).client).select("s", selection);
    CHECK(as<Rejected>(rejected).status == 409);
    CHECK(as<Rejected>(rejected).detail == "mismatch");
  }
}

TEST_SUITE("project registry") {
  TEST_CASE("distinguishes an absent conflux_flow field from false") {
    auto c = always(reply(200, Json::array({Json{{"code", "KD"}, {"workflow", "revisor"}}})));
    const auto without = HttpCcProjectRegistry(c.client).lookup("KD");
    CHECK(as<pw::RegistryFound>(without).hasConfluxFlowField == false);
    CHECK(as<pw::RegistryFound>(without).confluxFlow.is_null());
    CHECK(c.sent().at(0).url == "http://cc.test/v1/project-codes");
    CHECK(c.sent().at(0).method == "GET");
    CHECK_FALSE(c.sent().at(0).body.has_value());
    CHECK(c.sent().at(0).headers == Headers{{"accept", "application/json"}});

    const auto withFalse =
        HttpCcProjectRegistry(always(reply(200, Json{{"project_codes", Json::array({Json{{"code", "KD"}, {"conflux_flow", false}}})}})).client)
            .lookup("KD");
    CHECK(as<pw::RegistryFound>(withFalse).hasConfluxFlowField == true);
    CHECK(as<pw::RegistryFound>(withFalse).confluxFlow == Json(false));

    const auto shape = HttpCcProjectRegistry(always(reply(200, Json{{"weird", 1}})).client).lookup("KD");
    CHECK(as<pw::RegistryUnknown>(shape).reason == "project-codes の応答形式を解釈できません");
  }

  TEST_CASE("reads `projects`, reports missing codes, and maps transport and status failures") {
    const auto viaProjects =
        HttpCcProjectRegistry(always(reply(200, Json{{"projects", Json::array({1, Json{{"code", "KD"}, {"conflux_flow", true}}})}})).client)
            .lookup("KD");
    CHECK(as<pw::RegistryFound>(viaProjects).confluxFlow == Json(true));
    CHECK(std::holds_alternative<pw::RegistryMissing>(
        HttpCcProjectRegistry(always(reply(200, Json::array({Json{{"code", "OTHER"}}}))).client).lookup("KD")));
    // `project_codes ?? projects`: a non-null project_codes that is not an array does not fall through.
    CHECK(std::holds_alternative<pw::RegistryUnknown>(
        HttpCcProjectRegistry(always(reply(200, Json{{"project_codes", 1}, {"projects", Json::array()}})).client).lookup("KD")));
    CHECK(std::holds_alternative<pw::RegistryMissing>(
        HttpCcProjectRegistry(always(reply(200, Json{{"project_codes", nullptr}, {"projects", Json::array()}})).client).lookup("KD")));
    CHECK(as<pw::RegistryNotConnected>(HttpCcProjectRegistry(always(status(404)).client).lookup("KD")).reason ==
          "Cc に /v1/project-codes がありません");
    CHECK(as<pw::RegistryUnknown>(HttpCcProjectRegistry(always(status(502)).client).lookup("KD")).reason == "Cc エラー 502");
    CHECK(as<pw::RegistryUnknown>(HttpCcProjectRegistry(always(status(403)).client).lookup("KD")).reason == "Cc が照会を拒否 403");
    CHECK(as<pw::RegistryNotConnected>(HttpCcProjectRegistry(always(refused()).client).lookup("KD")).reason ==
          "Cc に接続できません (ECONNREFUSED)");
    CHECK(std::holds_alternative<pw::RegistryUnknown>(
        HttpCcProjectRegistry(always(Reply{0, std::nullopt, CcTransportError::timeout()}).client).lookup("KD")));
    CHECK(std::holds_alternative<pw::RegistryUnknown>(HttpCcProjectRegistry(always(status(200)).client).lookup("KD")));
  }
}

TEST_SUITE("routes Cc has not defined yet") {
  TEST_CASE("report not_connected / unavailable without sending anything") {
    auto c = always(reply(200, Json::object()));
    CHECK(as<ir::SpawnUnavailable>(HttpCcSpawnGateway(c.client, {}).lookup("k")).reason ==
          "Cc の spawn 照会経路が未定義 (CONFLUX_CC_SPAWN_LOOKUP_PATH 未設定)");
    CHECK(as<NotConnected>(HttpCcSpawnGateway(c.client, {}).spawn(spawnPayload())).reason ==
          "Cc の Cf spawn 経路が未定義 (CONFLUX_CC_SPAWN_PATH 未設定)");
    CHECK(as<NotConnected>(HttpCcBuildTriggerGateway(c.client, std::nullopt).requestBuild(buildPayload())).reason ==
          "Cc のビルド要求経路が未定義 (CONFLUX_CC_BUILD_PATH 未設定)");
    CHECK(as<pr::IdentityUnavailable>(HttpCcIdentityGateway(c.client, std::nullopt).verify("t")).reason ==
          "Cc の役職照会経路が未定義 (CONFLUX_CC_IDENTITY_PATH 未設定)");
    // An empty path is "not configured" too (`!path` in TS).
    CHECK(std::holds_alternative<NotConnected>(HttpCcSpawnGateway(c.client, {std::string(), std::string()}).spawn(spawnPayload())));
    CHECK(std::holds_alternative<ir::SpawnUnavailable>(HttpCcSpawnGateway(c.client, {std::string(), std::string()}).lookup("k")));
    CHECK(std::holds_alternative<NotConnected>(HttpCcBuildTriggerGateway(c.client, std::string()).requestBuild(buildPayload())));
    CHECK(std::holds_alternative<pr::IdentityUnavailable>(HttpCcIdentityGateway(c.client, std::string()).verify("t")));
    CHECK(c.sent().empty());
  }

  TEST_CASE("a spawn 2xx without session_id is unknown, not success") {
    auto c = always(reply(200, Json::object()));
    const auto r = HttpCcSpawnGateway(c.client, {std::string("/v1/x"), std::nullopt}).spawn(spawnPayload());
    CHECK(as<UnknownOutcome>(r).reason == "Cc の応答に必要な項目がありません");
  }
}

TEST_SUITE("spawn gateway") {
  TEST_CASE("posts the spawn body and reads session_id / run_id") {
    auto c = always(reply(201, Json{{"session_id", "sess-9"}, {"run_id", "run-1"}}));
    auto payload = spawnPayload();
    payload.destination.address.set("channel", "c1");
    payload.sourceComments.push_back(ir::SpawnSourceComment{"cm1", "alice", "重い"});
    const auto r = HttpCcSpawnGateway(c.client, {std::string("/v1/cf/spawn"), std::nullopt}).spawn(payload);
    const auto& accepted = as<Accepted<ir::SpawnAccepted>>(r);
    CHECK(accepted.value.sessionId == "sess-9");
    CHECK(accepted.value.runId == std::optional<std::string>("run-1"));
    REQUIRE(c.sent().size() == 1);
    const auto& s = c.sent()[0];
    CHECK(s.url == "http://cc.test/v1/cf/spawn");
    CHECK(s.method == "POST");
    CHECK(s.headers == JSON_POST_HEADERS);
    const Json expected{{"idempotency_key", "k"},
                        {"project_code", "KD"},
                        {"destination", Json{{"kind", "discord"}, {"address", Json{{"channel", "c1"}}}}},
                        {"selection", selectionJson},
                        {"title", "t"},
                        {"brief", "b"},
                        {"requested_by", "r"},
                        {"source_comments", Json::array({Json{{"id", "cm1"}, {"author", "alice"}, {"body", "重い"}}})}};
    CHECK(bodyOf(s) == expected);
    CHECK(bodyOf(s).dump() == expected.dump());  // same key order

    const auto noRun = HttpCcSpawnGateway(always(reply(200, Json{{"session_id", "s"}, {"run_id", 7}})).client, {std::string("/p"), std::nullopt})
                           .spawn(spawnPayload());
    CHECK_FALSE(as<Accepted<ir::SpawnAccepted>>(noRun).value.runId.has_value());
    CHECK(std::holds_alternative<UnknownOutcome>(
        HttpCcSpawnGateway(always(reply(200, Json{{"session_id", ""}})).client, {std::string("/p"), std::nullopt}).spawn(spawnPayload())));
  }

  TEST_CASE("lookup encodes the key and maps every response") {
    const SpawnRoutes routes{std::nullopt, std::string("/v1/cf/spawns")};
    auto c = always(reply(200, Json{{"session_id", "sess-9"}}));
    const auto found = HttpCcSpawnGateway(c.client, routes).lookup("a b/&é");
    CHECK(as<ir::SpawnFound>(found).sessionId == "sess-9");
    CHECK_FALSE(as<ir::SpawnFound>(found).runId.has_value());
    CHECK(c.sent().at(0).url == "http://cc.test/v1/cf/spawns?idempotency_key=a%20b%2F%26%C3%A9");
    CHECK(c.sent().at(0).method == "GET");
    CHECK_FALSE(c.sent().at(0).body.has_value());

    CHECK(as<ir::SpawnFound>(HttpCcSpawnGateway(always(reply(200, Json{{"session_id", "s"}, {"run_id", "r"}})).client, routes).lookup("k"))
              .runId == std::optional<std::string>("r"));
    CHECK(std::holds_alternative<ir::SpawnAbsent>(HttpCcSpawnGateway(always(status(404)).client, routes).lookup("k")));
    CHECK(as<ir::SpawnUnavailable>(HttpCcSpawnGateway(always(status(500)).client, routes).lookup("k")).reason == "Cc エラー 500");
    CHECK(as<ir::SpawnUnavailable>(HttpCcSpawnGateway(always(status(409)).client, routes).lookup("k")).reason == "Cc エラー 409");
    CHECK(as<ir::SpawnUnavailable>(HttpCcSpawnGateway(always(reply(200, Json::object())).client, routes).lookup("k")).reason ==
          "照会応答に session_id がありません");
    CHECK(as<ir::SpawnUnavailable>(HttpCcSpawnGateway(always(refused()).client, routes).lookup("k")).reason ==
          "Cc に接続できません (ECONNREFUSED)");
  }
}

TEST_SUITE("build trigger gateway") {
  TEST_CASE("posts the build body, with branch only when set") {
    auto c = always(reply(202, Json::object()));
    auto payload = buildPayload();
    payload.branch = "feature/x";
    payload.platforms = {"web", "win"};
    CHECK(std::holds_alternative<Accepted<AcceptedTrue>>(HttpCcBuildTriggerGateway(c.client, std::string("/v1/cf/build")).requestBuild(payload)));
    const auto& s = c.sent().at(0);
    CHECK(s.url == "http://cc.test/v1/cf/build");
    CHECK(s.method == "POST");
    CHECK(s.headers == JSON_POST_HEADERS);
    CHECK(*s.body ==
          R"({"dedupe_key":"k","project_code":"KD","tide":"a","variant":"b","commit":"c","branch":"feature/x","platforms":["web","win"]})");

    payload.branch = std::string();
    HttpCcBuildTriggerGateway(c.client, std::string("/v1/cf/build")).requestBuild(payload);
    CHECK(*c.sent().at(1).body == R"({"dedupe_key":"k","project_code":"KD","tide":"a","variant":"b","commit":"c","platforms":["web","win"]})");

    CHECK(std::holds_alternative<NotConnected>(HttpCcBuildTriggerGateway(always(status(405)).client, std::string("/b")).requestBuild(payload)));
    CHECK(std::holds_alternative<Rejected>(HttpCcBuildTriggerGateway(always(status(422)).client, std::string("/b")).requestBuild(payload)));
  }
}

TEST_SUITE("identity gateway") {
  TEST_CASE("sends the bearer token and maps the response") {
    auto c = always(reply(200, Json{{"actor_id", "u1"}, {"roles", Json::array({"lead", "dev"})}}));
    const auto v = HttpCcIdentityGateway(c.client, std::string("/v1/whoami")).verify("tok");
    CHECK(as<pr::IdentityVerified>(v).actorId == "u1");
    CHECK(as<pr::IdentityVerified>(v).roles == std::vector<std::string>{"lead", "dev"});
    const auto& s = c.sent().at(0);
    CHECK(s.url == "http://cc.test/v1/whoami");
    CHECK(s.method == "GET");
    CHECK_FALSE(s.body.has_value());
    CHECK(s.headers == Headers{{"accept", "application/json"}, {"authorization", "Bearer tok"}});

    const std::optional<std::string> path("/v1/whoami");
    CHECK(as<pr::IdentityUnauthenticated>(HttpCcIdentityGateway(c.client, path).verify(std::nullopt)).reason == "本人確認トークンがありません");
    CHECK(std::holds_alternative<pr::IdentityUnauthenticated>(HttpCcIdentityGateway(c.client, path).verify(std::string())));
    CHECK(c.sent().size() == 1);
    CHECK(as<pr::IdentityUnauthenticated>(HttpCcIdentityGateway(always(status(401)).client, path).verify("t")).reason ==
          "Cc が本人確認を拒否 (401)");
    CHECK(as<pr::IdentityUnauthenticated>(HttpCcIdentityGateway(always(status(403)).client, path).verify("t")).reason ==
          "Cc が本人確認を拒否 (403)");
    CHECK(as<pr::IdentityUnavailable>(HttpCcIdentityGateway(always(status(404)).client, path).verify("t")).reason == "Cc エラー 404");
    CHECK(as<pr::IdentityUnavailable>(HttpCcIdentityGateway(always(refused()).client, path).verify("t")).reason ==
          "Cc に接続できません (ECONNREFUSED)");
    const std::string malformed = "役職照会の応答形式を解釈できません";
    CHECK(as<pr::IdentityUnavailable>(HttpCcIdentityGateway(always(status(200)).client, path).verify("t")).reason == malformed);
    CHECK(as<pr::IdentityUnavailable>(
              HttpCcIdentityGateway(always(reply(200, Json{{"actor_id", "u"}, {"roles", Json::array({1})}})).client, path).verify("t"))
              .reason == malformed);
    CHECK(as<pr::IdentityUnavailable>(HttpCcIdentityGateway(always(reply(200, Json{{"roles", Json::array()}})).client, path).verify("t"))
              .reason == malformed);
  }
}

TEST_SUITE("management events gateway") {
  const mf::ManagementSignal signal{"cf:comment:comment_1", mf::SignalKind::Comment, "KD", "variant/v1",
                                    mf::SignalOrigin::Human, "p: 重い",           "2026-10-01T00:00:00.000Z"};

  TEST_CASE("posts the Cc CC-MGMT-02 body and reads created") {
    auto c = always(reply(201, Json{{"created", true}}));
    const auto outcome = HttpCcManagementEventsGateway(c.client, std::string("/v1/management/events")).send(signal);
    CHECK(as<Accepted<mf::EventCreated>>(outcome).value.created == true);
    const auto& s = c.sent().at(0);
    CHECK(s.url == "http://cc.test/v1/management/events");
    CHECK(s.method == "POST");
    CHECK(s.headers == JSON_POST_HEADERS);
    CHECK(*s.body ==
          R"({"event_key":"cf:comment:comment_1","source":"cf","kind":"comment","project_code":"KD","target_key":"variant/v1","origin":"human","summary":"p: 重い","observed_at":1790812800000})");
  }

  TEST_CASE("is not_connected when disabled and maps 409 to rejected") {
    auto off = always(status(201));
    CHECK(std::holds_alternative<NotConnected>(HttpCcManagementEventsGateway(off.client, std::nullopt).send(signal)));
    CHECK(off.sent().empty());
    const auto conflict = HttpCcManagementEventsGateway(always(reply(409, Json{{"error", "event_key_conflict"}})).client,
                                                        std::string("/v1/management/events"))
                              .send(signal);
    CHECK(as<Rejected>(conflict).detail == "event_key_conflict");
    const auto noCreated = HttpCcManagementEventsGateway(always(reply(201, Json{{"created", "yes"}})).client, std::string("/p")).send(signal);
    CHECK(std::holds_alternative<UnknownOutcome>(noCreated));
    CHECK(as<Accepted<mf::EventCreated>>(
              HttpCcManagementEventsGateway(always(reply(200, Json{{"created", false}})).client, std::string("/p")).send(signal))
              .value.created == false);
  }
}

TEST_SUITE("unconfigured deploy gateway") {
  TEST_CASE("reports not_connected for every deploy") {
    const auto r = conflux::adapters::UnconfiguredDeployGateway().deploy(pr::DeployPayload{"d1", "staging", "uri", std::nullopt});
    CHECK(as<NotConnected>(r).reason == "デプロイ先 staging の実行手段が未確定のため未実行");
  }
}
