#include <doctest/doctest.h>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

#include "contracts/assess-checkout.contract.hpp"
#include "contracts/authorize-deploy.contract.hpp"
#include "contracts/next-spawn-action.contract.hpp"
#include "contracts/plan-variant.contract.hpp"
#include "evolution-streams/domain/flow-rules.hpp"
#include "flow-isolation/domain/selection.hpp"
#include "implementation-requests/domain/request-rules.hpp"
#include "playable-results/domain/deploy-authorization.hpp"
#include "shared/runtime.hpp"

using namespace conflux;

namespace {

const std::string at = "2026-09-18T00:00:00.000Z";

/** `true` from a TypeScript predicate: no violation. */
bool holds(const augur::Verdict& verdict) { return !verdict.has_value(); }
/** `typeof verdict === 'string'`: a violation with a reason. */
bool violated(const augur::Verdict& verdict) { return verdict.has_value() && !verdict->empty(); }

/** Sets (or, with nullopt, unsets) an environment variable for the rest of the process. */
void setEnv(const char* name, const std::optional<std::string>& value) {
#if defined(_WIN32)
  _putenv_s(name, value ? value->c_str() : "");
#else
  if (value) {
    setenv(name, value->c_str(), 1);
  } else {
    unsetenv(name);
  }
#endif
}

std::optional<std::string> getEnv(const char* name) {
#if defined(_MSC_VER)
#pragma warning(push)
#pragma warning(disable : 4996)
#endif
  const char* value = std::getenv(name);
#if defined(_MSC_VER)
#pragma warning(pop)
#endif
  return value == nullptr ? std::nullopt : std::optional<std::string>(value);
}

}  // namespace

/** The predicates themselves are tested against the real rules, so they cannot pass vacuously. */
TEST_SUITE("contract predicates hold for the rules") {
  TEST_CASE("C-1 duplicate variants") {
    using namespace conflux::evolution_streams;
    const std::vector<Tide> tides{{"t", "KD", "a", "a", "a", std::nullopt, std::nullopt, at}};
    const std::vector<Variant> variants{{"v", "KD", "t", "b", "b", "b", {}, std::nullopt, std::nullopt, at}};
    const VariantDraft draft{"KD", "t", "b", "x", "y", {}, std::nullopt};
    const Stamp stamp{"v2", at};
    CHECK(holds(contracts::plan_variant_checks.post(planVariant(tides, variants, draft, stamp), tides, variants, draft, stamp)));
    CHECK(violated(contracts::plan_variant_checks.post(Result<Variant>(variants[0]), tides, variants, draft, stamp)));
  }

  TEST_CASE("C-10 uncertain requests are not resent") {
    using namespace conflux::implementation_requests;
    for (const auto state : {RequestState::Requested, RequestState::Unknown, RequestState::Pending, RequestState::NotSent}) {
      ImplementationRequest request;
      request.state = state;
      CHECK(holds(contracts::next_spawn_action_checks.post(nextSpawnAction(request), request)));
    }
  }

  TEST_CASE("C-13 deploy authorisation") {
    using namespace conflux::playable_results;
    DeployAuthorizationInput input;
    input.settings = {{"staging"}, {"manager"}};
    input.identity = IdentityVerified{"u", {"member"}};
    input.command = {"KD", "a", "staging", "a", "staging"};
    CHECK(holds(contracts::authorize_deploy_checks.post(authorizeDeploy(input), input)));
  }

  TEST_CASE("C-14 dirty trees are never switched") {
    using namespace conflux::flow_isolation;
    const evolution_streams::BranchNamingPolicy policy{"evolution", "feature", evolution_streams::MainlineNaming::SuffixMain};
    const FlowSelection selection{"KD", "a", "b", "evolution/a/b/main", "feature/a/b/t"};
    for (const std::string branch : {"feature/x/y/z", "evolution/a/b/main", "main"}) {
      const Checkout checkout{branch, true};
      CHECK(holds(contracts::assess_checkout_checks.post(assessCheckout(policy, selection, checkout), policy, selection, checkout)));
    }
  }
}

TEST_SUITE("contract runtime") {
  TEST_CASE("wrapped rules write their verdicts to contracts.jsonl under VESTIGIUM_LOGS_DIR") {
    using namespace conflux::evolution_streams;
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / ("conflux-contracts-" + UuidIds().next("t"));
    const auto previous = getEnv("VESTIGIUM_LOGS_DIR");
    setEnv("VESTIGIUM_LOGS_DIR", dir.string());

    const std::vector<Tide> tides{{"t", "KD", "a", "a", "a", std::nullopt, std::nullopt, at}};
    const std::vector<Variant> variants{{"v", "KD", "t", "b", "b", "b", {}, std::nullopt, std::nullopt, at}};
    const VariantDraft draft{"KD", "t", "b", "x", "y", {}, std::nullopt};
    const Stamp stamp{"v2", at};
    // The injected planVariant observes the call; a duplicate is refused, so the contract holds.
    CHECK_FALSE(planVariant(tides, variants, draft, stamp).ok());
    // A rule that accepted the duplicate is reported as a violation with the predicate's reason.
    auto forged = augur::contract(
        [&](const std::vector<Tide>&, const std::vector<Variant>&, const VariantDraft&, const Stamp&) { return Result<Variant>(variants[0]); },
        augur::ContractSpec{"C-1", "test", "tests/shared/contracts.test.cpp"}, augur::NoPredicate{}, contracts::plan_variant_checks.post);
    CHECK(forged(tides, variants, draft, stamp).ok());

    setEnv("VESTIGIUM_LOGS_DIR", previous);
    std::ifstream in(dir / "contracts.jsonl");
    REQUIRE(in.good());
    std::vector<std::string> lines;
    for (std::string line; std::getline(in, line);) lines.push_back(line);
    in.close();
    fs::remove_all(dir);

    REQUIRE(lines.size() == 2);
    CHECK(lines[0].find("\"msg\":\"contract observed\"") != std::string::npos);
    CHECK(lines[0].find("\"contract\":\"C-1\"") != std::string::npos);
    CHECK(lines[0].find("\"where\":\"src/evolution-streams/domain/flow-rules.cpp:") != std::string::npos);
    CHECK(lines[0].find("\"phase\":\"ok\"") != std::string::npos);
    CHECK(lines[1].find("\"msg\":\"contract violated\"") != std::string::npos);
    CHECK(lines[1].find("\"phase\":\"post\"") != std::string::npos);
    CHECK(lines[1].find("\"reason\":\"duplicate variant accepted\"") != std::string::npos);
  }
}
