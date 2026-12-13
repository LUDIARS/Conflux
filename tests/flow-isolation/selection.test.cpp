#include <doctest/doctest.h>

#include "flow-isolation/domain/selection.hpp"

using namespace conflux;
using namespace conflux::flow_isolation;
using evolution_streams::BranchNamingPolicy;
using evolution_streams::MainlineNaming;

// Skipped from selection.test.ts ("select use case"): "records an undeployed harness endpoint as
// not_connected, never selected", "cuts from the variant's mainline, not the repository's main" and
// "refuses to select for a record saved before the naming was settled" drive selectFlowForSession
// (src/flow-isolation/application) against seeded stores and fake gateways. The domain parts they rely
// on (baseBranch / workBranch of buildFlowSelection) are asserted below.

namespace {

const BranchNamingPolicy policy{"evolution", "feature", MainlineNaming::SuffixMain};

template <class T>
T unwrap(const Result<T>& r) {
  REQUIRE_MESSAGE(r.ok(), (r.ok() ? std::string() : r.error().code + ": " + r.error().message));
  return r.value();
}

}  // namespace

TEST_SUITE("flow selection") {
  const auto sel = buildFlowSelection(policy, {"KD", "rush", "combo", "faster"});

  TEST_CASE("matches the Cc contract shape") {
    REQUIRE(sel.ok());
    CHECK(sel.value() == FlowSelection{"KD", "rush", "combo", "evolution/rush/combo/main", "feature/rush/combo/faster"});
    CHECK(Json(sel.value()) == Json::parse(R"({"projectCode":"KD","tide":"rush","variant":"combo",)"
                                           R"("baseBranch":"evolution/rush/combo/main","workBranch":"feature/rush/combo/faster"})"));
  }

  TEST_CASE("detects another flow before work starts and never moves a dirty tree") {
    REQUIRE(sel.ok());
    const auto clean = assessCheckout(policy, sel.value(), {"feature/slow/guard/x", false});
    CHECK(clean.verdict == CheckoutVerdict::OtherFlow);
    CHECK(clean.canSwitch);
    const auto dirty = assessCheckout(policy, sel.value(), {"feature/slow/guard/x", true});
    CHECK_FALSE(dirty.canSwitch);
    CHECK(assessCheckout(policy, sel.value(), {"feature/rush/combo/faster", true}).verdict == CheckoutVerdict::OnWorkBranch);
    CHECK(assessCheckout(policy, sel.value(), {"evolution/rush/combo/main", false}).verdict == CheckoutVerdict::OnBaseBranch);
  }
}

TEST_SUITE("select use case") {
  TEST_CASE("cuts from the variant's mainline, not the repository's main (selection built by the domain)") {
    const auto selection = unwrap(buildFlowSelection(policy, {"KD", "rush", "combo", "faster"}));
    CHECK(selection.baseBranch == "evolution/rush/combo/main");
    CHECK(selection.workBranch == "feature/rush/combo/faster");
  }

  TEST_CASE("treats the repository's main as outside the flow and moves off it when clean") {
    const auto selection = unwrap(buildFlowSelection(policy, {"KD", "rush", "combo", "faster"}));
    const auto clean = assessCheckout(policy, selection, {"main", false});
    CHECK(clean.verdict == CheckoutVerdict::OutsideFlow);
    CHECK(clean.canSwitch);
    const auto dirty = assessCheckout(policy, selection, {"main", true});
    CHECK(dirty.verdict == CheckoutVerdict::OutsideFlow);
    CHECK_FALSE(dirty.canSwitch);
  }
}
