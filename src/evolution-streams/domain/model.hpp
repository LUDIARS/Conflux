#pragma once
/**
 * Flow vocabulary (CF-FLOW-001):
 * - Tide (潮流): a large evolution direction of the game.
 * - Variant (亜流): a concrete rule system inside a tide. Each variant owns a mainline (本流).
 * - Revision (改修): one recorded change on a variant, with intent, rule diff and git reference.
 * "Flow" (流れ) is the umbrella term.
 */
#include <optional>
#include <string>
#include <vector>

#include "shared/js-key-order.hpp"
#include "shared/json.hpp"

namespace conflux::evolution_streams {

enum class TideStatus { Open, Closed };

/** 'human' | 'ai' | 'system'. Shared by every domain that records who originated something. */
enum class ProposalOrigin { Human, Ai, System };

}  // namespace conflux::evolution_streams

CONFLUX_ENUM_STRINGS(conflux::evolution_streams::TideStatus,
                     {conflux::evolution_streams::TideStatus::Open, "open"},
                     {conflux::evolution_streams::TideStatus::Closed, "closed"})
CONFLUX_ENUM_STRINGS(conflux::evolution_streams::ProposalOrigin,
                     {conflux::evolution_streams::ProposalOrigin::Human, "human"},
                     {conflux::evolution_streams::ProposalOrigin::Ai, "ai"},
                     {conflux::evolution_streams::ProposalOrigin::System, "system"})

namespace conflux::evolution_streams {

/** Why and by whom a tide was judged to have no prospect. Kept as first recorded (CF-TIDE-CLOSE-001). */
struct TideClosure {
  std::string reason;
  ProposalOrigin origin = ProposalOrigin::Human;
  std::string closedBy;
  std::string closedAt;
  bool operator==(const TideClosure&) const = default;
};

struct Tide {
  std::string id;
  std::string projectCode;
  std::string slug;
  std::string title;
  std::string concept_;
  /** Rows stored before tides could be closed have no status; read them through `tideStatus` (open). */
  std::optional<TideStatus> status;
  /** Present exactly when status is closed. */
  std::optional<TideClosure> closure;
  std::string createdAt;
  /** Stored property order (bookkeeping for JSON output; see shared/js-key-order.hpp). */
  JsKeyOrder keyOrder{};
  bool operator==(const Tide&) const = default;
};

TideStatus tideStatus(const Tide& tide);

/** Tide with its status made explicit, for responses and views (legacy rows read as open). */
Tide withTideStatus(const Tide& tide);

struct RuleEntry {
  std::string key;
  std::string text;
  bool operator==(const RuleEntry&) const = default;
};

struct BranchPoint {
  std::string variantId;
  /** Commit the variant was branched at, when known. */
  std::optional<std::string> commit;
  bool operator==(const BranchPoint&) const = default;
};

/** `Variant.proposal`: the improvement proposal a variant was created from. */
struct VariantProposal {
  std::string id;
  ProposalOrigin origin = ProposalOrigin::Human;
  std::vector<std::string> evidence;
  bool operator==(const VariantProposal&) const = default;
};

struct Variant {
  std::string id;
  std::string projectCode;
  std::string tideId;
  std::string slug;
  std::string title;
  std::string concept_;
  std::vector<RuleEntry> rules;
  std::optional<BranchPoint> branchedFrom;
  std::optional<VariantProposal> proposal;
  std::string createdAt;
  /** Stored property order (bookkeeping for JSON output; see shared/js-key-order.hpp). */
  JsKeyOrder keyOrder{};
  bool operator==(const Variant&) const = default;
};

struct RuleChange {
  std::string key;
  /** Absent when the rule is introduced by this change. */
  std::optional<std::string> before;
  /** Absent when the rule is removed by this change. */
  std::optional<std::string> after;
  bool operator==(const RuleChange&) const = default;
};

struct GitReference {
  std::string branch;
  std::optional<std::string> commit;
  bool operator==(const GitReference&) const = default;
};

struct Revision {
  std::string id;
  std::string projectCode;
  std::string tideId;
  std::string variantId;
  std::string intent;
  std::string summary;
  std::vector<RuleChange> ruleChanges;
  GitReference gitRef;
  std::string createdAt;
  bool operator==(const Revision&) const = default;
};

void to_json(Json& j, const TideClosure& v);
void from_json(const Json& j, TideClosure& v);
void to_json(Json& j, const Tide& v);
void from_json(const Json& j, Tide& v);
void to_json(Json& j, const RuleEntry& v);
void from_json(const Json& j, RuleEntry& v);
void to_json(Json& j, const BranchPoint& v);
void from_json(const Json& j, BranchPoint& v);
void to_json(Json& j, const VariantProposal& v);
void from_json(const Json& j, VariantProposal& v);
void to_json(Json& j, const Variant& v);
void from_json(const Json& j, Variant& v);
void to_json(Json& j, const RuleChange& v);
void from_json(const Json& j, RuleChange& v);
void to_json(Json& j, const GitReference& v);
void from_json(const Json& j, GitReference& v);
void to_json(Json& j, const Revision& v);
void from_json(const Json& j, Revision& v);

}  // namespace conflux::evolution_streams
