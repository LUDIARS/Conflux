#pragma once
#include <set>
#include <string>
#include <variant>

#include "augur/contract_runtime.hpp"
#include "evolution-streams/domain/flow-graph.hpp"

/** C-3: the graph keeps both branch sources and merge targets. */
namespace contracts {
inline const auto project_flow_graph_checks = augur::post_only(
    [](const conflux::evolution_streams::FlowGraph& graph, const conflux::evolution_streams::FlowGraphInput& input) -> augur::Verdict {
      using namespace conflux::evolution_streams;
      std::set<std::string> ids;
      for (const auto& v : input.variants) {
        for (const auto& t : input.tides) {
          if (t.id == v.tideId) {
            ids.insert(v.id);
            break;
          }
        }
      }
      for (const auto& v : input.variants) {
        if (!ids.count(v.id) || !v.branchedFrom || !ids.count(v.branchedFrom->variantId)) continue;
        bool found = false;
        for (const auto& e : graph.edges) {
          const auto* branched = std::get_if<BranchedEdge>(&e);
          found = found || (branched != nullptr && branched->to == v.id);
        }
        if (!found) return augur::fail("branch edge missing");
      }
      for (const auto& m : input.merges) {
        if (!ids.count(m.variantId)) continue;
        bool found = false;
        for (const auto& e : graph.edges) {
          const auto* merged = std::get_if<MergedEdge>(&e);
          found = found || (merged != nullptr && merged->from == m.variantId);
        }
        if (!found) return augur::fail("merge edge missing");
      }
      return augur::pass();
    });
}  // namespace contracts
