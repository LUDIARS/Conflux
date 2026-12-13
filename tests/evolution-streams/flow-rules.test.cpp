#include <doctest/doctest.h>

#include "evolution-streams/domain/flow-rules.hpp"
#include "evolution-streams/domain/variant-comparison.hpp"

using namespace conflux;
using namespace conflux::evolution_streams;

namespace {

const std::string at = "2026-09-18T00:00:00.000Z";

Tide baseTide() {
  Tide t;
  t.id = "t1";
  t.projectCode = "KD";
  t.slug = "rush";
  t.title = "速攻";
  t.concept_ = "c";
  t.createdAt = at;
  return t;
}

Variant baseVariant() {
  Variant v;
  v.id = "v1";
  v.projectCode = "KD";
  v.tideId = "t1";
  v.slug = "combo";
  v.title = "コンボ";
  v.concept_ = "c";
  v.rules = {RuleEntry{"turn-limit", "10"}};
  v.createdAt = at;
  return v;
}

RuleChange change(const std::string& key, std::optional<std::string> before, std::optional<std::string> after) {
  return RuleChange{key, std::move(before), std::move(after)};
}

}  // namespace

TEST_SUITE("tides and variants") {
  TEST_CASE("distinguishes multiple tides and variants in one project but rejects duplicates") {
    const Tide tide = baseTide();
    const Variant variant = baseVariant();
    CHECK_FALSE(planTide({tide}, TideDraft{"KD", "rush", "x", "y"}, Stamp{"t2", at}).ok());
    CHECK(planTide({tide}, TideDraft{"KD", "slow", "x", "y"}, Stamp{"t2", at}).ok());
    VariantDraft draft{"KD", "t1", "combo", "x", "y", {}, std::nullopt};
    CHECK_FALSE(planVariant({tide}, {variant}, draft, Stamp{"v2", at}).ok());
    draft.slug = "solo";
    CHECK(planVariant({tide}, {variant}, draft, Stamp{"v2", at}).ok());
  }

  TEST_CASE("refuses a tide of another project") {
    const auto r = planVariant({baseTide()}, {}, VariantDraft{"Mp", "t1", "a", "x", "y", {}, std::nullopt}, Stamp{"v", at});
    CHECK_FALSE(r.ok());
  }

  TEST_CASE("refuses a branch parent from another project") {
    Variant foreign = baseVariant();
    foreign.id = "vx";
    foreign.projectCode = "Mp";
    const auto r = planVariant({baseTide()}, {foreign}, VariantDraft{"KD", "t1", "b", "x", "y", {}, BranchPoint{"vx", std::nullopt}},
                               Stamp{"v", at});
    REQUIRE_FALSE(r.ok());
    CHECK(r.error().code == "parent_not_found");
  }
}

TEST_SUITE("revisions") {
  TEST_CASE("applies changes only when before matches the variant") {
    const Variant variant = baseVariant();
    CHECK_FALSE(applyRuleChanges(variant.rules, {change("turn-limit", "12", "8")}).ok());
    const auto ok = applyRuleChanges(variant.rules, {change("turn-limit", "10", "8"), change("bonus", std::nullopt, "+1")});
    REQUIRE(ok.ok());
    CHECK(ok.value() == std::vector<RuleEntry>{{"turn-limit", "8"}, {"bonus", "+1"}});
  }

  TEST_CASE("removes a rule when after is absent") {
    const auto r = applyRuleChanges(baseVariant().rules, {change("turn-limit", "10", std::nullopt)});
    REQUIRE(r.ok());
    CHECK(r.value().empty());
  }

  TEST_CASE("does not record a revision against another variant") {
    const auto r = planRevision(baseVariant(), RevisionDraft{"KD", "other", "i", "", {}, GitReference{"b", std::nullopt}}, Stamp{"r", at});
    CHECK_FALSE(r.ok());
  }

  TEST_CASE("target commit is the latest recorded commit of the variant") {
    auto rev = [](const std::string& id, const std::string& variantId, const std::string& createdAt, std::optional<std::string> commit) {
      Revision r;
      r.id = id;
      r.projectCode = "KD";
      r.tideId = "t1";
      r.variantId = variantId;
      r.intent = "i";
      r.summary = "";
      r.gitRef = GitReference{"b", std::move(commit)};
      r.createdAt = createdAt;
      return r;
    };
    const std::vector<Revision> revisions{rev("1", "v1", "2026-01-01", "aaa1111"), rev("2", "v1", "2026-01-02", "bbb2222"),
                                          rev("3", "v1", "2026-01-03", std::nullopt), rev("4", "v2", "2026-01-04", "ccc3333")};
    CHECK(targetCommitOf(revisions, "v1") == std::optional<std::string>("bbb2222"));
  }
}

TEST_SUITE("comparison") {
  TEST_CASE("shows concept and per-rule differences") {
    const Variant variant = baseVariant();
    Variant other = variant;
    other.id = "v2";
    other.title = "ソロ";
    other.concept_ = "d";
    other.rules = {RuleEntry{"turn-limit", "6"}, RuleEntry{"solo", "yes"}};
    const auto c = compareVariants(variant, other);
    REQUIRE(c.rules.size() == 2);
    CHECK(c.rules[0].key == "solo");
    CHECK(c.rules[0].state == RuleDiffState::OnlyRight);
    CHECK(c.rules[1].key == "turn-limit");
    CHECK(c.rules[1].state == RuleDiffState::Differs);
    CHECK(c.right.concept_ == "d");
  }
}
