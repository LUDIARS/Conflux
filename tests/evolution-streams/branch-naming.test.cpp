#include <doctest/doctest.h>

#include "evolution-streams/domain/branch-naming.hpp"
#include "evolution-streams/domain/slug.hpp"

using namespace conflux;
using namespace conflux::evolution_streams;

namespace {
const BranchNamingPolicy suffix{"evolution", "feature", MainlineNaming::SuffixMain};
BranchNamingPolicy bare() {
  BranchNamingPolicy p = suffix;
  p.mainline = MainlineNaming::VariantIsMainline;
  return p;
}
}  // namespace

TEST_SUITE("branch naming is data, not a hard-coded convention") {
  TEST_CASE("suffix-main puts the mainline under /main") {
    CHECK(mainlineBranchName(suffix, "rush", "combo") == "evolution/rush/combo/main");
  }

  TEST_CASE("variant-is-mainline uses the variant ref itself") {
    CHECK(mainlineBranchName(bare(), "rush", "combo") == "evolution/rush/combo");
  }

  TEST_CASE("work branches are feature/<tide>/<variant>/<task>") {
    const auto r = workBranchName(suffix, "rush", "combo", "shorter-turns");
    REQUIRE(r.ok());
    CHECK(r.value() == "feature/rush/combo/shorter-turns");
  }

  TEST_CASE("rejects task names that are not single ref segments") {
    CHECK_FALSE(workBranchName(suffix, "rush", "combo", "a/b").ok());
  }

  TEST_CASE("parses mainline and work branches per policy") {
    CHECK(parseFlowBranch(suffix, "evolution/rush/combo/main") == ParsedFlowBranch{MainlineBranch{"rush", "combo"}});
    CHECK(parseFlowBranch(suffix, "evolution/rush/combo") == ParsedFlowBranch{OtherBranch{}});
    CHECK(parseFlowBranch(bare(), "evolution/rush/combo") == ParsedFlowBranch{MainlineBranch{"rush", "combo"}});
    CHECK(parseFlowBranch(suffix, "feature/rush/combo/x") == ParsedFlowBranch{WorkBranch{"rush", "combo", "x"}});
    CHECK(parseFlowBranch(suffix, "main") == ParsedFlowBranch{OtherBranch{}});
    // The JSON shape keeps the `kind` discriminant.
    CHECK(Json(parseFlowBranch(suffix, "feature/rush/combo/x")) ==
          Json::parse(R"({"kind":"work","tide":"rush","variant":"combo","task":"x"})"));
  }

  TEST_CASE("rejects identical prefixes and unknown mainline styles") {
    BranchNamingPolicy same = suffix;
    same.workPrefix = "evolution";
    CHECK_FALSE(validateBranchNamingPolicy(same).ok());
    BranchNamingPolicy other = suffix;
    other.mainline = parseEnum<MainlineNaming>("other").value_or(MainlineNaming::Unrecognized);
    const auto r = validateBranchNamingPolicy(other);
    REQUIRE_FALSE(r.ok());
    CHECK(r.error().code == "invalid_mainline_naming");
  }

  TEST_CASE("reserves \"main\" and rejects ref-unsafe slugs") {
    CHECK_FALSE(validateSlug("亜流", "main").ok());
    CHECK_FALSE(validateSlug("亜流", "Upper").ok());
    CHECK(validateSlug("亜流", "ok-1").ok());
  }
}
