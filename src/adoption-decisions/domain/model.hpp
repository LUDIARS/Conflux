#pragma once
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include "evolution-streams/domain/model.hpp"
#include "shared/js-key-order.hpp"
#include "shared/json.hpp"

namespace conflux::adoption_decisions {

/** `Verdict | 'held'` ('adopted' | 'declined' | 'held'). Only automatic decisions hold. */
enum class Verdict { Adopted, Declined, Held };
enum class AutomaticVerdict { Adopt, Hold, Reject };
enum class IntegrationSource { Cc, Revisor, Github };

/** 'human' | 'ai' | 'system'. */
using DecisionOrigin = evolution_streams::ProposalOrigin;

}  // namespace conflux::adoption_decisions

CONFLUX_ENUM_STRINGS(conflux::adoption_decisions::Verdict,
                     {conflux::adoption_decisions::Verdict::Adopted, "adopted"},
                     {conflux::adoption_decisions::Verdict::Declined, "declined"},
                     {conflux::adoption_decisions::Verdict::Held, "held"})
CONFLUX_ENUM_STRINGS(conflux::adoption_decisions::AutomaticVerdict,
                     {conflux::adoption_decisions::AutomaticVerdict::Adopt, "adopt"},
                     {conflux::adoption_decisions::AutomaticVerdict::Hold, "hold"},
                     {conflux::adoption_decisions::AutomaticVerdict::Reject, "reject"})
CONFLUX_ENUM_STRINGS(conflux::adoption_decisions::IntegrationSource,
                     {conflux::adoption_decisions::IntegrationSource::Cc, "cc"},
                     {conflux::adoption_decisions::IntegrationSource::Revisor, "revisor"},
                     {conflux::adoption_decisions::IntegrationSource::Github, "github"})

namespace conflux::adoption_decisions {

struct AutomaticDecisionTrace {
  AutomaticVerdict verdict = AutomaticVerdict::Hold;
  std::string fingerprint;
  std::vector<std::string> playtestIds;
  std::vector<std::string> ratingIds;
  bool operator==(const AutomaticDecisionTrace&) const = default;
};

/**
 * Code integration is a fact reported by Cc/Rv/GitHub, separate from the human verdict
 * (CF-MERGE-001). An adopted decision starts as `awaiting` and is never shown as integrated
 * until a report arrives. `state`: 'not_applicable' | 'awaiting' | 'integrated' | 'integration_failed'.
 */
struct IntegrationNotApplicable {
  bool operator==(const IntegrationNotApplicable&) const = default;
};
struct IntegrationAwaiting {
  bool operator==(const IntegrationAwaiting&) const = default;
};
struct IntegrationIntegrated {
  IntegrationSource source = IntegrationSource::Cc;
  std::string ref;
  std::string reportedAt;
  bool operator==(const IntegrationIntegrated&) const = default;
};
struct IntegrationFailed {
  IntegrationSource source = IntegrationSource::Cc;
  std::string detail;
  std::string reportedAt;
  bool operator==(const IntegrationFailed&) const = default;
};
using IntegrationStatus = std::variant<IntegrationNotApplicable, IntegrationAwaiting, IntegrationIntegrated, IntegrationFailed>;

/** The `state` spelling of an integration status. */
const char* integrationState(const IntegrationStatus& status);

struct AdoptionTarget {
  std::optional<std::string> commit;
  std::optional<std::string> buildId;
  std::vector<std::string> artifactIds;
  bool operator==(const AdoptionTarget&) const = default;
};

struct AdoptionDecision {
  std::string id;
  std::string projectCode;
  std::string tideId;
  std::string variantId;
  Verdict verdict = Verdict::Declined;
  AdoptionTarget target;
  std::string reason;
  std::string decidedBy;
  /** Absent on manual decisions recorded before origin was stored (read as human). */
  std::optional<DecisionOrigin> origin;
  std::optional<AutomaticDecisionTrace> automation;
  std::vector<std::string> relatedCommentIds;
  /** Rating summary text visible at decision time, kept so later rating changes do not rewrite history. */
  std::optional<std::string> ratingDigest;
  IntegrationStatus integration;
  std::string decidedAt;
  /** Stored property order (bookkeeping for JSON output; see shared/js-key-order.hpp). */
  JsKeyOrder keyOrder{};
  bool operator==(const AdoptionDecision&) const = default;
};

void to_json(Json& j, const AutomaticDecisionTrace& v);
void from_json(const Json& j, AutomaticDecisionTrace& v);
void to_json(Json& j, const IntegrationStatus& v);
void from_json(const Json& j, IntegrationStatus& v);
void to_json(Json& j, const AdoptionTarget& v);
void from_json(const Json& j, AdoptionTarget& v);
void to_json(Json& j, const AdoptionDecision& v);
void from_json(const Json& j, AdoptionDecision& v);

}  // namespace conflux::adoption_decisions
