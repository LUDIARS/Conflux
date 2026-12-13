#include "evolution-streams/domain/graph-layout.hpp"

#include <algorithm>

namespace conflux::evolution_streams {

namespace {

/** Position in flow terms: `lane` is the tide, `step` is how far along the flow the node is. */
struct FlowSlot {
  const GraphNode* node;
  /** Tide index; the official rules span every lane, so they sit on the lanes' midpoint. */
  double lane;
  double step;
};

struct Slotted {
  std::vector<FlowSlot> slots;
  double lanes;
  double steps;
};

/** Step 0 is the official rules, step 1 each tide, then its variants in creation order. */
Slotted slotFlowGraph(const FlowGraph& graph) {
  std::vector<const GraphNode*> tides;
  for (const auto& n : graph.nodes) {
    if (std::holds_alternative<TideNode>(n)) tides.push_back(&n);
  }
  const double lanes = std::max(static_cast<double>(tides.size()), 1.0);
  Slotted out{{}, lanes, 2};
  for (const auto& n : graph.nodes) {
    if (std::holds_alternative<OfficialNode>(n)) {
      out.slots.push_back(FlowSlot{&n, (lanes - 1) / 2, 0});
      break;
    }
  }
  for (std::size_t lane = 0; lane < tides.size(); ++lane) {
    const GraphNode* tide = tides[lane];
    out.slots.push_back(FlowSlot{tide, static_cast<double>(lane), 1});
    double index = 0;
    for (const auto& n : graph.nodes) {
      const auto* variant = std::get_if<VariantNode>(&n);
      if (variant == nullptr || variant->tideId != nodeId(*tide)) continue;
      out.slots.push_back(FlowSlot{&n, static_cast<double>(lane), index + 2});
      index += 1;
    }
    out.steps = std::max(out.steps, index + 2);
  }
  return out;
}

}  // namespace

GraphLayout layoutFlowGraph(const FlowGraph& graph, FlowOrientation orientation) {
  const Slotted slotted = slotFlowGraph(graph);
  const double lanes = slotted.lanes;
  const double steps = slotted.steps;
  const double margin = LAYOUT.margin;
  const double nodeWidth = LAYOUT.nodeWidth;
  const double nodeHeight = LAYOUT.nodeHeight;
  GraphLayout layout;
  auto place = [&](const FlowSlot& s, double& x, double& y) {
    if (orientation == FlowOrientation::Rightward) {
      x = margin + nodeWidth / 2 + s.step * LAYOUT.stepWidth;
      y = margin + nodeHeight / 2 + s.lane * LAYOUT.laneHeight;
    } else {
      // Upward: step 0 sits at the bottom edge and later steps climb toward the top.
      x = margin + nodeWidth / 2 + s.lane * LAYOUT.laneWidth;
      y = layout.height - margin - nodeHeight / 2 - s.step * LAYOUT.stepHeight;
    }
  };
  if (orientation == FlowOrientation::Rightward) {
    layout.width = margin * 2 + (steps - 1) * LAYOUT.stepWidth + nodeWidth;
    layout.height = margin * 2 + (lanes - 1) * LAYOUT.laneHeight + nodeHeight;
  } else {
    layout.width = margin * 2 + (lanes - 1) * LAYOUT.laneWidth + nodeWidth;
    layout.height = margin * 2 + (steps - 1) * LAYOUT.stepHeight + nodeHeight;
  }
  // `new Map(slots.map(s => [s.node.id, ...]))`: a repeated id keeps its first position and last placement.
  for (const auto& s : slotted.slots) {
    PlacedNode placed{*s.node, 0, 0};
    place(s, placed.x, placed.y);
    const std::string& id = nodeId(*s.node);
    auto it = std::find_if(layout.nodes.begin(), layout.nodes.end(), [&](const PlacedNode& p) { return nodeId(p.node) == id; });
    if (it != layout.nodes.end()) *it = std::move(placed);
    else layout.nodes.push_back(std::move(placed));
  }
  for (const auto& edge : graph.edges) {
    auto from = std::find_if(layout.nodes.begin(), layout.nodes.end(), [&](const PlacedNode& p) { return nodeId(p.node) == edgeFrom(edge); });
    auto to = std::find_if(layout.nodes.begin(), layout.nodes.end(), [&](const PlacedNode& p) { return nodeId(p.node) == edgeTo(edge); });
    if (from == layout.nodes.end() || to == layout.nodes.end()) continue;
    layout.edges.push_back(PlacedEdge{edge, from->x, from->y, to->x, to->y});
  }
  return layout;
}

void to_json(Json& j, const PlacedNode& v) {
  j = Json::object();
  j["node"] = v.node;
  j["x"] = jsonNumber(v.x);
  j["y"] = jsonNumber(v.y);
}
void to_json(Json& j, const PlacedEdge& v) {
  j = Json::object();
  j["edge"] = v.edge;
  j["x1"] = jsonNumber(v.x1);
  j["y1"] = jsonNumber(v.y1);
  j["x2"] = jsonNumber(v.x2);
  j["y2"] = jsonNumber(v.y2);
}
void to_json(Json& j, const GraphLayout& v) {
  j = Json::object();
  j["width"] = jsonNumber(v.width);
  j["height"] = jsonNumber(v.height);
  j["nodes"] = v.nodes;
  j["edges"] = v.edges;
}

}  // namespace conflux::evolution_streams
