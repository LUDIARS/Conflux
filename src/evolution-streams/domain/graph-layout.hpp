#pragma once
#include <vector>

#include "evolution-streams/domain/flow-graph.hpp"
#include "shared/json.hpp"

namespace conflux::evolution_streams {

struct PlacedNode {
  GraphNode node;
  double x = 0;
  double y = 0;
};

struct PlacedEdge {
  GraphEdge edge;
  double x1 = 0;
  double y1 = 0;
  double x2 = 0;
  double y2 = 0;
};

struct GraphLayout {
  double width = 0;
  double height = 0;
  std::vector<PlacedNode> nodes;
  std::vector<PlacedEdge> edges;
};

/**
 * Which way the flow advances on screen. `rightward` (wide screens): progress runs left → right
 * and tides branch vertically. `upward` (narrow screens): progress runs bottom → top and tides
 * branch horizontally.
 */
enum class FlowOrientation { Rightward, Upward };

}  // namespace conflux::evolution_streams

CONFLUX_ENUM_STRINGS(conflux::evolution_streams::FlowOrientation,
                     {conflux::evolution_streams::FlowOrientation::Rightward, "rightward"},
                     {conflux::evolution_streams::FlowOrientation::Upward, "upward"})

namespace conflux::evolution_streams {

struct LayoutConstants {
  /** Spacing between steps along the flow when it runs horizontally (node width + gap). */
  double stepWidth;
  /** Spacing between steps along the flow when it runs vertically (node height + gap). */
  double stepHeight;
  /** Spacing between tide lanes when they stack vertically. */
  double laneHeight;
  /** Spacing between tide lanes when they sit side by side. */
  double laneWidth;
  double margin;
  double nodeWidth;
  double nodeHeight;
};

inline constexpr LayoutConstants LAYOUT{220, 90, 90, 220, 40, 180, 52};

GraphLayout layoutFlowGraph(const FlowGraph& graph, FlowOrientation orientation);

void to_json(Json& j, const PlacedNode& v);
void to_json(Json& j, const PlacedEdge& v);
void to_json(Json& j, const GraphLayout& v);

}  // namespace conflux::evolution_streams
