#pragma once
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include "evolution-streams/domain/branch-naming.hpp"
#include "evolution-streams/domain/model.hpp"
#include "shared/json.hpp"

namespace conflux::evolution_streams {

/**
 * Projection of flow state into a graph (CF-GRAPH-001). Merges point at the
 * official-rules node, so the structure is a DAG rather than a tree.
 */
struct OfficialNode {
  std::string id;
  std::string label;
  bool operator==(const OfficialNode&) const = default;
};
struct TideNode {
  std::string id;
  std::string label;
  std::string concept_;
  std::optional<bool> closed;
  bool operator==(const TideNode&) const = default;
};
struct VariantNode {
  std::string id;
  std::string tideId;
  std::string label;
  std::string concept_;
  /** Absent while the project's branch naming is undecided. */
  std::optional<std::string> mainlineBranch;
  bool operator==(const VariantNode&) const = default;
};
/** `kind`: 'official' | 'tide' | 'variant'. */
using GraphNode = std::variant<OfficialNode, TideNode, VariantNode>;

enum class IntegrationMark { Awaiting, Integrated, IntegrationFailed };

}  // namespace conflux::evolution_streams

CONFLUX_ENUM_STRINGS(conflux::evolution_streams::IntegrationMark,
                     {conflux::evolution_streams::IntegrationMark::Awaiting, "awaiting"},
                     {conflux::evolution_streams::IntegrationMark::Integrated, "integrated"},
                     {conflux::evolution_streams::IntegrationMark::IntegrationFailed, "integration_failed"})

namespace conflux::evolution_streams {

struct ContainsEdge {
  std::string from;
  std::string to;
  bool operator==(const ContainsEdge&) const = default;
};
struct BranchedEdge {
  std::string from;
  std::string to;
  std::optional<std::string> commit;
  bool operator==(const BranchedEdge&) const = default;
};
struct MergedEdge {
  std::string from;
  std::string to;
  IntegrationMark integration = IntegrationMark::Awaiting;
  bool operator==(const MergedEdge&) const = default;
};
/** `kind`: 'contains' | 'branched' | 'merged'. */
using GraphEdge = std::variant<ContainsEdge, BranchedEdge, MergedEdge>;

struct FlowGraph {
  std::vector<GraphNode> nodes;
  std::vector<GraphEdge> edges;
};

/** Adoption facts needed by the projection; kept minimal so this domain does not own decisions. */
struct MergeMark {
  std::string variantId;
  IntegrationMark integration = IntegrationMark::Awaiting;
};

inline constexpr const char* OFFICIAL_NODE_ID = "official";

struct FlowGraphInput {
  std::vector<Tide> tides;
  std::vector<Variant> variants;
  std::vector<MergeMark> merges;
  std::optional<BranchNamingPolicy> naming;
};

FlowGraph projectFlowGraph(const FlowGraphInput& input);

const std::string& nodeId(const GraphNode& node);
const std::string& edgeFrom(const GraphEdge& edge);
const std::string& edgeTo(const GraphEdge& edge);

void to_json(Json& j, const OfficialNode& v);
void to_json(Json& j, const TideNode& v);
void to_json(Json& j, const VariantNode& v);
void to_json(Json& j, const GraphNode& v);
void to_json(Json& j, const ContainsEdge& v);
void to_json(Json& j, const BranchedEdge& v);
void to_json(Json& j, const MergedEdge& v);
void to_json(Json& j, const GraphEdge& v);
void to_json(Json& j, const FlowGraph& v);

}  // namespace conflux::evolution_streams
