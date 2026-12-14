#include <doctest/doctest.h>

#include <algorithm>

#include "evolution-streams/domain/flow-graph.hpp"
#include "evolution-streams/domain/graph-layout.hpp"

using namespace conflux;
using namespace conflux::evolution_streams;

namespace {

const std::string at = "2026-09-18T00:00:00.000Z";

Tide tide(const std::string& id, const std::string& slug, const std::string& title, const std::string& concept_) {
  Tide t;
  t.id = id;
  t.projectCode = "KD";
  t.slug = slug;
  t.title = title;
  t.concept_ = concept_;
  t.createdAt = at;
  return t;
}

Variant variant(const std::string& id, const std::string& tideId, const std::string& slug, const std::string& title) {
  Variant v;
  v.id = id;
  v.projectCode = "KD";
  v.tideId = tideId;
  v.slug = slug;
  v.title = title;
  v.concept_ = "c";
  v.createdAt = at;
  return v;
}

std::vector<Tide> tides() { return {tide("t1", "rush", "速攻", "a"), tide("t2", "slow", "持久", "b")}; }

std::vector<Variant> variants() {
  Variant v2 = variant("v2", "t2", "guard", "ガード");
  v2.branchedFrom = BranchPoint{"v1", std::string("abc1234")};
  return {variant("v1", "t1", "combo", "コンボ"), v2};
}

const VariantNode* variantNode(const FlowGraph& g, const std::string& id) {
  for (const auto& n : g.nodes) {
    if (nodeId(n) == id) return std::get_if<VariantNode>(&n);
  }
  return nullptr;
}

const PlacedNode& placed(const GraphLayout& layout, const std::string& id) {
  const auto it = std::find_if(layout.nodes.begin(), layout.nodes.end(), [&](const PlacedNode& p) { return nodeId(p.node) == id; });
  REQUIRE_MESSAGE(it != layout.nodes.end(), "node " << id << " is placed");
  return *it;
}

}  // namespace

TEST_SUITE("flow graph projection") {
  const FlowGraph graph = projectFlowGraph(
      {tides(), variants(), {MergeMark{"v2", IntegrationMark::Awaiting}}, BranchNamingPolicy{"evolution", "feature", MainlineNaming::SuffixMain}});

  TEST_CASE("shows branch source and merge target (not a tree)") {
    CHECK(std::any_of(graph.edges.begin(), graph.edges.end(), [](const GraphEdge& e) {
      const auto* b = std::get_if<BranchedEdge>(&e);
      return b != nullptr && b->from == "v1" && b->to == "v2";
    }));
    CHECK(std::any_of(graph.edges.begin(), graph.edges.end(), [](const GraphEdge& e) {
      const auto* m = std::get_if<MergedEdge>(&e);
      return m != nullptr && m->from == "v2" && m->to == OFFICIAL_NODE_ID && m->integration == IntegrationMark::Awaiting;
    }));
  }

  TEST_CASE("labels each variant with its mainline branch under the naming policy") {
    const auto* v1 = variantNode(graph, "v1");
    REQUIRE(v1 != nullptr);
    CHECK(v1->mainlineBranch == std::optional<std::string>("evolution/rush/combo/main"));
  }

  TEST_CASE("omits mainline labels while naming is undecided") {
    const auto g = projectFlowGraph({tides(), variants(), {}, std::nullopt});
    const auto* v1 = variantNode(g, "v1");
    REQUIRE(v1 != nullptr);
    CHECK_FALSE(v1->mainlineBranch.has_value());
    CHECK_FALSE(Json(g.nodes[3]).contains("mainlineBranch"));
  }

  TEST_CASE("orientation") {
    // v3 comes after v1 in the same tide, so it is one step further along the flow.
    auto all = variants();
    all.push_back(variant("v3", "t1", "finisher", "決め手"));
    const auto flow = projectFlowGraph({tides(), all, {MergeMark{"v2", IntegrationMark::Awaiting}}, std::nullopt});

    SUBCASE("rightward: the flow advances to the right and tides branch vertically") {
      const auto layout = layoutFlowGraph(flow, FlowOrientation::Rightward);
      CHECK(placed(layout, "t1").x > placed(layout, OFFICIAL_NODE_ID).x);
      CHECK(placed(layout, "v3").x > placed(layout, "v1").x);
      CHECK(placed(layout, "v3").y == placed(layout, "v1").y);
      CHECK(placed(layout, "t1").y != placed(layout, "t2").y);
      CHECK(placed(layout, "t1").x == placed(layout, "t2").x);
      CHECK(layout.edges.size() == flow.edges.size());
    }

    SUBCASE("upward: the flow advances toward the top and tides branch horizontally") {
      const auto layout = layoutFlowGraph(flow, FlowOrientation::Upward);
      CHECK(placed(layout, "t1").y < placed(layout, OFFICIAL_NODE_ID).y);
      CHECK(placed(layout, "v3").y < placed(layout, "v1").y);
      CHECK(placed(layout, "v3").x == placed(layout, "v1").x);
      CHECK(placed(layout, "t1").x != placed(layout, "t2").x);
      CHECK(placed(layout, "t1").y == placed(layout, "t2").y);
      CHECK(layout.edges.size() == flow.edges.size());
    }

    SUBCASE("keeps every node inside the drawing in both orientations") {
      for (const auto orientation : {FlowOrientation::Rightward, FlowOrientation::Upward}) {
        const auto layout = layoutFlowGraph(flow, orientation);
        for (const auto& p : layout.nodes) {
          INFO(toString(orientation), " ", p.x, ",", p.y);
          CHECK((p.x > 0 && p.x < layout.width && p.y > 0 && p.y < layout.height));
        }
      }
    }
  }
}
