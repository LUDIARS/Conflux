#include <doctest/doctest.h>

#include <algorithm>

#include "adoption-decisions/domain/decision-rules.hpp"
#include "evolution-streams/domain/flow-graph.hpp"

using namespace conflux;
using namespace conflux::adoption_decisions;

// The TS decision test drives decideAdoption / recordIntegration (src/adoption-decisions/application) and
// loadProjectOverview (src/evolution-streams/application) over seeded stores. Those use-case paths
// belong to the application-layer port. Ported here: every assertion on domain behaviour, driven
// through the domain functions those use cases call (planDecision, applyIntegrationReport,
// describeIntegration, officialLineage, projectFlowGraph). The use-case-level cases, with the store
// seeding and the overview read model, are in decision-use-cases.test.cpp.

namespace {

const std::string COMMIT_A = "aaaaaaa1111111";
const std::string COMMIT_B = "bbbbbbb2222222";
const std::string at = "2026-09-18T00:00:00.000Z";

template <class T>
T unwrap(const Result<T>& r) {
  REQUIRE_MESSAGE(r.ok(), (r.ok() ? std::string() : r.error().code + ": " + r.error().message));
  return r.value();
}

const DecisionVariant variant{"variant_1", "KD", "tide_1"};
/** seedPlayableBuild: one succeeded build of COMMIT_A with two artifacts. */
const PlayableEvidence playableA{COMMIT_A, "build_1", {"artifact_1", "artifact_2"}};

DecisionDraft draft(Verdict verdict, std::optional<std::string> commit, std::string reason) {
  return DecisionDraft{"KD", variant.id, verdict, std::move(commit), std::move(reason), "dir", {}, std::nullopt};
}

}  // namespace

TEST_SUITE("adoption decisions (合流)") {
  TEST_CASE("adopting requires a playable artifact of exactly that version") {
    // decideAdoption hands planDecision the playable evidence of the requested commit only.
    const auto none = planDecision({variant, std::nullopt}, draft(Verdict::Adopted, COMMIT_B, "r"), {"d1", at});
    REQUIRE_FALSE(none.ok());
    CHECK(none.error().code == "no_playable_artifact");
    const auto mismatched = planDecision({variant, playableA}, draft(Verdict::Adopted, COMMIT_B, "r"), {"d1", at});
    REQUIRE_FALSE(mismatched.ok());
    CHECK(mismatched.error().code == "no_playable_artifact");
    const auto ok = unwrap(planDecision({variant, playableA}, draft(Verdict::Adopted, COMMIT_A, "軸に合う"), {"d1", at}));
    CHECK(ok.target.commit == COMMIT_A);
    CHECK(ok.target.artifactIds.size() == 2);
  }

  TEST_CASE("adopted is shown as not integrated until Cc/Rv/GitHub report it") {
    const auto d = unwrap(planDecision({variant, playableA}, draft(Verdict::Adopted, COMMIT_A, "r"), {"d1", at}));
    CHECK(std::holds_alternative<IntegrationAwaiting>(d.integration));
    CHECK(describeIntegration(d.integration).find("未統合") != std::string::npos);
    const auto wrong =
        applyIntegrationReport(d, IntegrationReport{d.id, IntegrationSource::Revisor, COMMIT_B, IntegrationOutcome::Integrated, "pr-1", std::nullopt}, at);
    CHECK_FALSE(wrong.ok());
    const auto done = unwrap(
        applyIntegrationReport(d, IntegrationReport{d.id, IntegrationSource::Revisor, COMMIT_A, IntegrationOutcome::Integrated, "pr-1", std::nullopt}, at));
    CHECK(std::holds_alternative<IntegrationIntegrated>(done.integration));
    // loadProjectOverview projects the integrated decision as a merged edge marked integrated.
    evolution_streams::Variant v;
    v.id = variant.id;
    v.projectCode = "KD";
    v.tideId = variant.tideId;
    evolution_streams::Tide t;
    t.id = variant.tideId;
    t.projectCode = "KD";
    const auto graph = evolution_streams::projectFlowGraph({{t}, {v}, {{d.variantId, evolution_streams::IntegrationMark::Integrated}}, std::nullopt});
    CHECK(std::any_of(graph.edges.begin(), graph.edges.end(), [](const evolution_streams::GraphEdge& e) {
      const auto* m = std::get_if<evolution_streams::MergedEdge>(&e);
      return m != nullptr && m->integration == evolution_streams::IntegrationMark::Integrated;
    }));
  }

  TEST_CASE("declines keep their reason and do not enter the official lineage") {
    const auto d = unwrap(planDecision({variant, std::nullopt}, draft(Verdict::Declined, std::nullopt, "冗長"), {"d1", at}));
    CHECK(d.reason == "冗長");
    CHECK(officialLineage({d}).empty());
    const auto empty = planDecision({variant, std::nullopt}, draft(Verdict::Declined, std::nullopt, " "), {"d2", at});
    CHECK_FALSE(empty.ok());
  }
}
