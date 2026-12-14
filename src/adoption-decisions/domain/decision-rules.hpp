#pragma once
#include <optional>
#include <string>
#include <vector>

#include "adoption-decisions/domain/model.hpp"
#include "evolution-streams/domain/flow-rules.hpp"
#include "shared/result.hpp"

namespace conflux::adoption_decisions {

struct DecisionDraft {
  std::string projectCode;
  std::string variantId;
  Verdict verdict = Verdict::Declined;
  std::optional<std::string> commit;
  std::string reason;
  std::string decidedBy;
  std::vector<std::string> relatedCommentIds;
  std::optional<std::string> ratingDigest;
};

/** Playable evidence for the version being decided on, supplied by playable-results. */
struct PlayableEvidence {
  std::string commit;
  std::string buildId;
  std::vector<std::string> artifactIds;
};

/** The variant facts a decision needs (a Variant's id, projectCode and tideId). */
struct DecisionVariant {
  std::string id;
  std::string projectCode;
  std::string tideId;
};

struct DecisionContext {
  DecisionVariant variant;
  std::optional<PlayableEvidence> evidence;
};

/** `{ id, at }`: the same shape as evolution_streams::Stamp. */
using DecisionStamp = evolution_streams::Stamp;

/**
 * Records a human merge (合流) decision. Adoption requires a playable artifact of exactly
 * the chosen commit, so an unplayed version cannot become official rules. Declines keep
 * their reason too. Who may decide is still undecided; only the decider's name is required.
 */
Result<AdoptionDecision> planDecision(const DecisionContext& ctx, const DecisionDraft& draft, const DecisionStamp& stamp);

enum class IntegrationOutcome { Integrated, Failed };

}  // namespace conflux::adoption_decisions

CONFLUX_ENUM_STRINGS(conflux::adoption_decisions::IntegrationOutcome,
                     {conflux::adoption_decisions::IntegrationOutcome::Integrated, "integrated"},
                     {conflux::adoption_decisions::IntegrationOutcome::Failed, "failed"})

namespace conflux::adoption_decisions {

struct IntegrationReport {
  std::string decisionId;
  IntegrationSource source = IntegrationSource::Cc;
  std::string commit;
  IntegrationOutcome outcome = IntegrationOutcome::Integrated;
  std::string ref;
  std::optional<std::string> detail;
};

/** Applies an integration fact from Cc/Rv/GitHub. Only adopted decisions for the same commit move. */
Result<AdoptionDecision> applyIntegrationReport(const AdoptionDecision& decision, const IntegrationReport& report, const std::string& at);

std::string describeIntegration(const IntegrationStatus& status);

/** Official-rules lineage: adopted decisions, newest first. Declines are kept but not official. */
std::vector<AdoptionDecision> officialLineage(const std::vector<AdoptionDecision>& decisions);

}  // namespace conflux::adoption_decisions
