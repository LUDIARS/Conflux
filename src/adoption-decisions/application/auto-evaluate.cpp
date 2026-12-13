#include "adoption-decisions/application/auto-evaluate.hpp"

#include <algorithm>
#include <vector>

#include "adoption-decisions/domain/adoption-evidence.hpp"
#include "adoption-decisions/domain/auto-adoption-rules.hpp"
#include "adoption-decisions/domain/auto-decision.hpp"
#include "adoption-decisions/domain/decision-history.hpp"
#include "cc-management-feed/application/signal-use-cases.hpp"
#include "cc-management-feed/domain/outcome-signals.hpp"
#include "evolution-streams/application/flow-use-cases.hpp"
#include "evolution-streams/domain/flow-rules.hpp"
#include "playable-results/domain/result-status.hpp"
#include "project-workspaces/application/workspace-use-cases.hpp"
#include "project-workspaces/domain/autonomous-adoption-policy.hpp"
#include "shared/js-json.hpp"
#include "shared/sha256.hpp"
#include "shared/text.hpp"

namespace conflux::adoption_decisions {

using cc_management_feed::adoptionSignal;
using cc_management_feed::queueSignal;
using evolution_streams::requireVariant;
using project_workspaces::requireWorkspace;

Result<Evaluation> evaluateVariant(const AutoEvaluationDeps& deps, const std::string& projectCode, const std::string& variantId) {
  return deps.workspacesSerial->run(projectCode, [&]() -> Result<Evaluation> {
    auto workspace = requireWorkspace(deps.workspaces, projectCode);
    if (!workspace) return workspace.failure();
    auto variant = requireVariant(deps.variants, projectCode, variantId);
    if (!variant) return variant.failure();
    const auto history = deps.decisions->listByProject(projectCode);
    const auto effectiveMap = effectiveDecisions(history);
    const AdoptionDecision* effectivePtr = effectiveMap.get(variantId);
    const std::optional<AdoptionDecision> effective = effectivePtr ? std::optional<AdoptionDecision>(*effectivePtr) : std::nullopt;
    if (effective && !effective->automation) return Evaluation{EvaluationKind::Manual, effective};

    const auto policy = workspace.value().autonomousAdoption.value_or(project_workspaces::DEFAULT_AUTONOMOUS_ADOPTION);
    // Repair a failed outbox write before returning or evaluating further evidence.
    if (effective) queueSignal(deps, adoptionSignal(*effective), deps.clock->now());
    if (!policy.enabled) return Evaluation{EvaluationKind::Disabled, std::nullopt};
    if (effective && effective->verdict != Verdict::Held) return Evaluation{EvaluationKind::Automatic, effective};

    const auto revisions = deps.revisions->listByProject(projectCode);
    const auto builds = deps.builds->listByProject(projectCode);
    const auto artifacts = deps.artifacts->listByProject(projectCode);
    const auto playtests = deps.playtestResults->listByProject(projectCode);
    const auto ratings = deps.ratings->listByProject(projectCode);
    const auto commit = evolution_streams::targetCommitOf(revisions, variantId);
    playable_results::VariantResultInput statusInput;
    statusInput.variantId = variantId;
    if (commit && !commit->empty()) statusInput.targetCommit = commit;
    statusInput.builds = builds;
    statusInput.artifacts = artifacts;
    const auto status = playable_results::variantResultStatus(statusInput);
    const auto evidence = collectAdoptionEvidence(status, playtests, ratings);

    std::vector<std::string> artifactIds;
    for (const auto& artifact : status.targetArtifacts) artifactIds.push_back(artifact.id);
    std::sort(artifactIds.begin(), artifactIds.end(), [](const std::string& a, const std::string& b) { return utf16Less(a, b); });
    Json fingerprintSource = Json::array();
    fingerprintSource.push_back(policy.minPlaytests);
    fingerprintSource.push_back(policy.minRatings);
    fingerprintSource.push_back(policy.minRatingScore);
    fingerprintSource.push_back(policy.maxCriticalBugs);
    fingerprintSource.push_back(policy.maxFailureRate);
    // `undefined` inside an array is written as null by JSON.stringify.
    fingerprintSource.push_back(commit ? Json(*commit) : Json(nullptr));
    fingerprintSource.push_back(status.targetBuild ? Json(status.targetBuild->id) : Json(nullptr));
    fingerprintSource.push_back(artifactIds);
    fingerprintSource.push_back(evidence.metrics);
    fingerprintSource.push_back(evidence.playtestIds);
    fingerprintSource.push_back(evidence.ratingIds);
    const auto fingerprint = sha256Hex(jsJsonStringify(fingerprintSource));

    for (const auto& entry : history) {
      if (entry.variantId == variantId && entry.automation && entry.automation->fingerprint == fingerprint) {
        queueSignal(deps, adoptionSignal(entry), deps.clock->now());
        return Evaluation{EvaluationKind::Automatic, entry};
      }
    }
    const evolution_streams::Stamp stamp{deps.ids->next("decision"), deps.clock->now()};
    auto planned = planAutoDecision(variant.value(), evidence, assessAdoption(policy, evidence.metrics), fingerprint, stamp);
    if (!planned) return planned.failure();
    deps.decisions->put(planned.value());
    queueSignal(deps, adoptionSignal(planned.value()), deps.clock->now());
    return Evaluation{EvaluationKind::Automatic, planned.value()};
  });
}

void to_json(Json& j, const Evaluation& v) {
  j = Json::object();
  j["kind"] = v.kind;
  putOpt(j, "decision", v.decision);
}

}  // namespace conflux::adoption_decisions
