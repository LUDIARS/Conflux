// decision.test.ts as written in TS: the use cases (decideAdoption / recordIntegration) and the
// overview read model (loadProjectOverview) over a seeded store. decision.test.cpp keeps the
// domain-level port of the same cases.
#include <doctest/doctest.h>

#include <algorithm>
#include <regex>

#include "adoption-decisions/application/decision-use-cases.hpp"
#include "adoption-decisions/domain/decision-rules.hpp"
#include "evolution-streams/application/project-overview.hpp"
#include "support/fixtures.hpp"
#include "support/seed.hpp"

using namespace conflux;
using namespace conflux::testing;
using namespace conflux::adoption_decisions;

namespace {

DecisionDraft draft(const std::string& variantId, Verdict verdict, std::optional<std::string> commit, const std::string& reason) {
  return DecisionDraft{"KD", variantId, verdict, std::move(commit), reason, "dir", {}, std::nullopt};
}

IntegrationInput integration(const std::string& decisionId, const std::string& commit) {
  IntegrationInput input;
  input.projectCode = "KD";
  input.decisionId = decisionId;
  input.source = IntegrationSource::Revisor;
  input.commit = commit;
  input.outcome = IntegrationOutcome::Integrated;
  input.ref = "pr-1";
  return input;
}

}  // namespace

TEST_SUITE("adoption decisions (合流) use cases") {
  TEST_CASE("adopting requires a playable artifact of exactly that version") {
    auto [deps, gateways, db] = testDeps();
    const auto s = seedProject(deps);
    seedPlayableBuild(deps, s, COMMIT_A);
    const auto none = decideAdoption(deps, draft(s.variant.id, Verdict::Adopted, COMMIT_B, "r"));
    CHECK(errorCode(none) == "no_playable_artifact");
    const auto ok = unwrap(decideAdoption(deps, draft(s.variant.id, Verdict::Adopted, COMMIT_A, "軸に合う")));
    CHECK(ok.target.commit == COMMIT_A);
    CHECK(ok.target.artifactIds.size() == 2);
  }

  TEST_CASE("adopted is shown as not integrated until Cc/Rv/GitHub report it") {
    auto [deps, gateways, db] = testDeps();
    const auto s = seedProject(deps);
    seedPlayableBuild(deps, s, COMMIT_A);
    const auto d = unwrap(decideAdoption(deps, draft(s.variant.id, Verdict::Adopted, COMMIT_A, "r")));
    CHECK(std::string(integrationState(d.integration)) == "awaiting");
    CHECK(std::regex_search(describeIntegration(d.integration), std::regex("未統合")));
    const auto wrong = recordIntegration(deps, integration(d.id, COMMIT_B));
    CHECK_FALSE(wrong.ok());
    const auto done = unwrap(recordIntegration(deps, integration(d.id, COMMIT_A)));
    CHECK(std::string(integrationState(done.integration)) == "integrated");
    const auto o = unwrap(evolution_streams::loadProjectOverview(deps, "KD"));
    CHECK(std::any_of(o.graph.edges.begin(), o.graph.edges.end(), [](const evolution_streams::GraphEdge& e) {
      const auto* merged = std::get_if<evolution_streams::MergedEdge>(&e);
      return merged && merged->integration == evolution_streams::IntegrationMark::Integrated;
    }));
  }

  TEST_CASE("declines keep their reason and do not enter the official lineage") {
    auto [deps, gateways, db] = testDeps();
    const auto s = seedProject(deps);
    const auto d = unwrap(decideAdoption(deps, draft(s.variant.id, Verdict::Declined, std::nullopt, "冗長")));
    CHECK(d.reason == "冗長");
    CHECK(officialLineage({d}).empty());
    const auto empty = decideAdoption(deps, draft(s.variant.id, Verdict::Declined, std::nullopt, " "));
    CHECK_FALSE(empty.ok());
  }
}
