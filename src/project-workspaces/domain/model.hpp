#pragma once
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include "evolution-streams/domain/branch-naming.hpp"
#include "project-workspaces/domain/autonomous-adoption-policy.hpp"
#include "shared/js-key-order.hpp"
#include "shared/js-record.hpp"
#include "shared/json.hpp"

namespace conflux::project_workspaces {

/**
 * 'subsidiary' | 'discord' | 'slack'. `Unrecognized` (no spelling) stands for a value outside the
 * union from an unchecked request body; planWorkspace refuses it as `invalid_destination`.
 */
enum class SpawnDestinationKind { Subsidiary, Discord, Slack, Unrecognized };

/**
 * 'variant-mainline-updated' | 'work-branch-submitted'. `Unrecognized` (no spelling) stands for an
 * unchecked value; planWorkspace refuses it as `invalid_build_settings`.
 */
enum class BuildTrigger { VariantMainlineUpdated, WorkBranchSubmitted, Unrecognized };

}  // namespace conflux::project_workspaces

CONFLUX_ENUM_STRINGS(conflux::project_workspaces::SpawnDestinationKind,
                     {conflux::project_workspaces::SpawnDestinationKind::Subsidiary, "subsidiary"},
                     {conflux::project_workspaces::SpawnDestinationKind::Discord, "discord"},
                     {conflux::project_workspaces::SpawnDestinationKind::Slack, "slack"})
CONFLUX_ENUM_STRINGS(conflux::project_workspaces::BuildTrigger,
                     {conflux::project_workspaces::BuildTrigger::VariantMainlineUpdated, "variant-mainline-updated"},
                     {conflux::project_workspaces::BuildTrigger::WorkBranchSubmitted, "work-branch-submitted"})

namespace conflux::project_workspaces {

/**
 * A preconfigured place a Cf work request may be spawned to. Cc owns the actual
 * affiliation/delivery; Cf only keeps the address it will hand over.
 */
struct SpawnDestination {
  std::string id;
  SpawnDestinationKind kind = SpawnDestinationKind::Subsidiary;
  std::string label;
  JsRecord<std::string> address;
  bool operator==(const SpawnDestination&) const = default;
};

struct RatingItem {
  std::string key;
  std::string label;
  bool operator==(const RatingItem&) const = default;
};

/**
 * The scale ratings are posted on (CF-DEBUG-001). Settled on 2026-09-20 as one axis, how much fun
 * it was, from 1 to 5; a project may declare its own. Records written before that may have none,
 * and ratings stay refused for those until the project is configured again.
 * min/max are JS numbers (validated as integers by planWorkspace).
 */
struct RatingScale {
  double min = 0;
  double max = 0;
  std::vector<RatingItem> items;
  bool operator==(const RatingScale&) const = default;
};

struct BuildSettings {
  std::vector<BuildTrigger> triggers;
  std::vector<std::string> platforms;
  bool operator==(const BuildSettings&) const = default;
};

/**
 * Where a build may be deployed and which Cc role names count as "manager or above". An empty
 * `managerRoles` means deploy is not permitted at all.
 */
struct DeploySettings {
  std::vector<std::string> environments;
  std::vector<std::string> managerRoles;
  bool operator==(const DeploySettings&) const = default;
};

/** Cf Flow on/off is owned by Cc (`project_codes.conflux_flow`). Cf only stores what it observed. */
struct FlowEnabled {
  std::string observedAt;
  bool operator==(const FlowEnabled&) const = default;
};
struct FlowDisabled {
  std::string observedAt;
  bool operator==(const FlowDisabled&) const = default;
};
struct FlowNotConnected {
  std::optional<std::string> observedAt;
  std::string reason;
  bool operator==(const FlowNotConnected&) const = default;
};
struct FlowUnknown {
  std::optional<std::string> observedAt;
  std::string reason;
  bool operator==(const FlowUnknown&) const = default;
};
/** `state`: 'enabled' | 'disabled' | 'not_connected' | 'unknown'. */
using FlowObservation = std::variant<FlowEnabled, FlowDisabled, FlowNotConnected, FlowUnknown>;

/** The `state` spelling of an observation. */
const char* flowObservationState(const FlowObservation& observation);

struct ProjectWorkspace {
  /** Equal to projectCode; one workspace per Cf project. */
  std::string id;
  std::string projectCode;
  std::string name;
  /** Project code as registered in Cc (may differ from the Cf code). */
  std::string ccProjectCode;
  /** Absent only on records written before a project was configured again. */
  std::optional<evolution_streams::BranchNamingPolicy> branchNaming;
  std::vector<SpawnDestination> spawnDestinations;
  std::optional<RatingScale> ratingScale;
  BuildSettings build;
  DeploySettings deploy;
  /** Whether the game's debug screen may post here. Effective only while Cc reports conflux_flow = true. */
  bool debugIntake = false;
  std::optional<AutonomousAdoptionPolicy> autonomousAdoption;
  FlowObservation flowObservation = FlowUnknown{std::nullopt, "Cc 未照会"};
  std::string createdAt;
  std::string updatedAt;
  /** Stored property order (bookkeeping for JSON output; see shared/js-key-order.hpp). */
  JsKeyOrder keyOrder{};
  bool operator==(const ProjectWorkspace&) const = default;
};

void to_json(Json& j, const SpawnDestination& v);
void from_json(const Json& j, SpawnDestination& v);
void to_json(Json& j, const RatingItem& v);
void from_json(const Json& j, RatingItem& v);
void to_json(Json& j, const RatingScale& v);
void from_json(const Json& j, RatingScale& v);
void to_json(Json& j, const BuildSettings& v);
void from_json(const Json& j, BuildSettings& v);
void to_json(Json& j, const DeploySettings& v);
void from_json(const Json& j, DeploySettings& v);
void to_json(Json& j, const FlowObservation& v);
void from_json(const Json& j, FlowObservation& v);
void to_json(Json& j, const ProjectWorkspace& v);
void from_json(const Json& j, ProjectWorkspace& v);

}  // namespace conflux::project_workspaces
