#pragma once
#include <optional>
#include <string>
#include <vector>

#include "evolution-streams/domain/model.hpp"
#include "shared/result.hpp"

namespace conflux::evolution_streams {

struct TideDraft {
  std::string projectCode;
  std::string slug;
  std::string title;
  std::string concept_;
};

struct VariantDraft {
  std::string projectCode;
  std::string tideId;
  std::string slug;
  std::string title;
  std::string concept_;
  std::vector<RuleEntry> rules;
  std::optional<BranchPoint> branchedFrom;
};

struct RevisionDraft {
  std::string projectCode;
  std::string variantId;
  std::string intent;
  std::string summary;
  std::vector<RuleChange> ruleChanges;
  GitReference gitRef;
};

/** Id and time assigned to a record being created. */
struct Stamp {
  std::string id;
  std::string at;
};

Result<Tide> planTide(const std::vector<Tide>& existing, const TideDraft& draft, const Stamp& stamp);

Result<Variant> planVariant(const std::vector<Tide>& tides, const std::vector<Variant>& variants, const VariantDraft& draft,
                            const Stamp& stamp);

/**
 * Applies rule changes to one variant's rule set. `before` must match the current text,
 * so a change written against another variant (or a stale view) is rejected instead of
 * silently overwriting history.
 */
Result<std::vector<RuleEntry>> applyRuleChanges(const std::vector<RuleEntry>& rules, const std::vector<RuleChange>& changes);

struct PlannedRevision {
  Revision revision;
  Variant variant;
};

Result<PlannedRevision> planRevision(const Variant& variant, const RevisionDraft& draft, const Stamp& stamp);

/** Latest commit recorded for a variant; the version its playable result must match. */
std::optional<std::string> targetCommitOf(const std::vector<Revision>& revisions, const std::string& variantId);

}  // namespace conflux::evolution_streams
