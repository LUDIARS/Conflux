#include "evolution-streams/domain/flow-graph.hpp"

#include <map>
#include <set>
#include "augur/contract_runtime.hpp" /* augur-inject:import:341181c2 */
#include "../../../contracts/project-flow-graph.contract.hpp" /* augur-inject:contract-predicate:a2ac0b0b */

namespace conflux::evolution_streams {

FlowGraph projectFlowGraph(const FlowGraphInput& input) { return ::augur::invoke_observed(::augur::ContractSpec{"C-3", "c7258113", "src/evolution-streams/domain/flow-graph.cpp:8"}, contracts::project_flow_graph_checks, [&]() -> FlowGraph { /* augur-inject:contract-wrap:c7258113 */
  std::map<std::string, const Tide*> tideById;
  for (const auto& t : input.tides) tideById[t.id] = &t;  // later duplicates win, as in `new Map`
  std::set<std::string> variantIds;
  for (const auto& v : input.variants) variantIds.insert(v.id);
  FlowGraph graph;
  graph.nodes.push_back(OfficialNode{OFFICIAL_NODE_ID, "正式ルール"});

  for (const auto& tide : input.tides) {
    TideNode node{tide.id, tide.title, tide.concept_, std::nullopt};
    if (tide.status == TideStatus::Closed) node.closed = true;
    graph.nodes.push_back(std::move(node));
  }
  for (const auto& variant : input.variants) {
    const auto found = tideById.find(variant.tideId);
    if (found == tideById.end()) continue;
    const Tide& tide = *found->second;
    VariantNode node{variant.id, tide.id, variant.title, variant.concept_, std::nullopt};
    if (input.naming) node.mainlineBranch = mainlineBranchName(*input.naming, tide.slug, variant.slug);
    graph.nodes.push_back(std::move(node));
    graph.edges.push_back(ContainsEdge{tide.id, variant.id});
    if (variant.branchedFrom && variantIds.count(variant.branchedFrom->variantId) != 0) {
      BranchedEdge edge{variant.branchedFrom->variantId, variant.id, std::nullopt};
      if (variant.branchedFrom->commit && !variant.branchedFrom->commit->empty()) edge.commit = variant.branchedFrom->commit;
      graph.edges.push_back(std::move(edge));
    }
  }
  for (const auto& merge : input.merges) {
    if (variantIds.count(merge.variantId) == 0) continue;
    graph.edges.push_back(MergedEdge{merge.variantId, OFFICIAL_NODE_ID, merge.integration});
  }
  return graph;
}, input); /* augur-inject:contract-end:c7258113 */ }

const std::string& nodeId(const GraphNode& node) {
  return std::visit([](const auto& n) -> const std::string& { return n.id; }, node);
}
const std::string& edgeFrom(const GraphEdge& edge) {
  return std::visit([](const auto& e) -> const std::string& { return e.from; }, edge);
}
const std::string& edgeTo(const GraphEdge& edge) {
  return std::visit([](const auto& e) -> const std::string& { return e.to; }, edge);
}

void to_json(Json& j, const OfficialNode& v) { j = Json{{"kind", "official"}, {"id", v.id}, {"label", v.label}}; }
void to_json(Json& j, const TideNode& v) {
  j = Json{{"kind", "tide"}, {"id", v.id}, {"label", v.label}, {"concept", v.concept_}};
  putOpt(j, "closed", v.closed);
}
void to_json(Json& j, const VariantNode& v) {
  j = Json{{"kind", "variant"}, {"id", v.id}, {"tideId", v.tideId}, {"label", v.label}, {"concept", v.concept_}};
  putOpt(j, "mainlineBranch", v.mainlineBranch);
}
void to_json(Json& j, const GraphNode& v) {
  std::visit([&](const auto& n) { to_json(j, n); }, v);
}
void to_json(Json& j, const ContainsEdge& v) { j = Json{{"kind", "contains"}, {"from", v.from}, {"to", v.to}}; }
void to_json(Json& j, const BranchedEdge& v) {
  j = Json{{"kind", "branched"}, {"from", v.from}, {"to", v.to}};
  putOpt(j, "commit", v.commit);
}
void to_json(Json& j, const MergedEdge& v) {
  j = Json{{"kind", "merged"}, {"from", v.from}, {"to", v.to}, {"integration", v.integration}};
}
void to_json(Json& j, const GraphEdge& v) {
  std::visit([&](const auto& e) { to_json(j, e); }, v);
}
void to_json(Json& j, const FlowGraph& v) {
  j = Json::object();
  j["nodes"] = v.nodes;
  j["edges"] = v.edges;
}

}  // namespace conflux::evolution_streams
