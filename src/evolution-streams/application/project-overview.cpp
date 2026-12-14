#include "evolution-streams/application/project-overview.hpp"

#include <algorithm>

#include "adoption-decisions/domain/decision-rules.hpp"
#include "evolution-streams/domain/flow-rules.hpp"
#include "project-workspaces/application/workspace-use-cases.hpp"

namespace conflux::evolution_streams {

using adoption_decisions::AdoptionDecision;
using project_workspaces::requireWorkspace;

namespace {

IntegrationMark mergeMark(const AdoptionDecision& d) {
  if (std::holds_alternative<adoption_decisions::IntegrationIntegrated>(d.integration)) return IntegrationMark::Integrated;
  if (std::holds_alternative<adoption_decisions::IntegrationFailed>(d.integration)) return IntegrationMark::IntegrationFailed;
  return IntegrationMark::Awaiting;
}

template <class T, class Pred>
std::vector<T> filtered(const std::vector<T>& items, Pred pred) {
  std::vector<T> out;
  for (const auto& item : items) {
    if (pred(item)) out.push_back(item);
  }
  return out;
}

}  // namespace

Result<ProjectOverview> loadProjectOverview(const OverviewDeps& deps, const std::string& projectCode,
                                            const std::optional<std::string>& selectedVariantId) {
  auto ws = requireWorkspace(deps.workspaces, projectCode);
  if (!ws) return ws.failure();
  const auto storedTides = deps.tides->listByProject(projectCode);
  const auto variants = deps.variants->listByProject(projectCode);
  const auto revisions = deps.revisions->listByProject(projectCode);
  const auto comments = deps.comments->listByProject(projectCode);
  const auto ratings = deps.ratings->listByProject(projectCode);
  const auto decisions = deps.decisions->listByProject(projectCode);
  const auto requests = deps.requests->listByProject(projectCode);
  const auto selections = deps.selections->listByProject(projectCode);
  const auto builds = deps.builds->listByProject(projectCode);
  const auto artifacts = deps.artifacts->listByProject(projectCode);
  const auto deployments = deps.deployments->listByProject(projectCode);

  std::vector<TideView> tides;
  tides.reserve(storedTides.size());
  for (const auto& t : storedTides) tides.push_back(withTideStatus(t));
  const auto adopted = adoption_decisions::officialLineage(decisions);
  FlowGraphInput graphInput;
  graphInput.tides = tides;
  graphInput.variants = variants;
  for (const auto& d : adopted) graphInput.merges.push_back(MergeMark{d.variantId, mergeMark(d)});
  if (ws.value().branchNaming) graphInput.naming = ws.value().branchNaming;
  auto graph = projectFlowGraph(graphInput);

  const Variant* variant = nullptr;
  if (selectedVariantId && !selectedVariantId->empty()) {
    for (const auto& v : variants) {
      if (v.id == *selectedVariantId) {
        variant = &v;
        break;
      }
    }
  }
  const TideView* tide = nullptr;
  if (variant) {
    for (const auto& t : tides) {
      if (t.id == variant->tideId) {
        tide = &t;
        break;
      }
    }
  }

  std::optional<VariantDetail> selected;
  if (variant && tide) {
    const auto variantComments = filtered(comments, [&](const play_feedback::Comment& c) { return c.variantId == variant->id; });
    auto targetCommit = targetCommitOf(revisions, variant->id);
    playable_results::VariantResultInput resultInput;
    resultInput.variantId = variant->id;
    if (targetCommit && !targetCommit->empty()) resultInput.targetCommit = targetCommit;
    resultInput.builds = builds;
    resultInput.artifacts = artifacts;
    auto result = playable_results::variantResultStatus(resultInput);

    play_feedback::FollowUpFacts facts;
    for (const auto& r : requests) {
      facts.requests.push_back({r.id, r.title, std::string(toString(r.state)), r.sourceCommentIds});
    }
    for (const auto& d : decisions) {
      facts.decisions.push_back({d.id, std::string(toString(d.verdict)), d.reason, d.relatedCommentIds});
    }
    for (const auto& c : comments) {
      if (const auto* ai = std::get_if<play_feedback::AiSummaryAuthor>(&c.author)) facts.summaries.push_back({c.id, ai->sourceCommentIds});
    }

    VariantDetail detail;
    detail.variant = *variant;
    detail.tide = *tide;
    detail.revisions = filtered(revisions, [&](const Revision& r) { return r.variantId == variant->id; });
    detail.threads = play_feedback::buildThreads(variantComments);
    for (const auto& c : variantComments) {
      if (std::holds_alternative<play_feedback::HumanAuthor>(c.author)) detail.traces.push_back(play_feedback::traceComment(c.id, facts));
    }
    std::optional<std::string> currentBuildId;
    if (result.targetBuild) currentBuildId = result.targetBuild->id;
    detail.ratings =
        play_feedback::summarizeRatings(filtered(ratings, [&](const play_feedback::Rating& r) { return r.variantId == variant->id; }), currentBuildId);
    detail.result = std::move(result);
    detail.builds = filtered(builds, [&](const playable_results::Build& b) { return b.variantId == variant->id; });
    detail.deployments = filtered(deployments, [&](const playable_results::Deployment& d) { return d.variantId == variant->id; });
    detail.requests = filtered(requests, [&](const implementation_requests::ImplementationRequest& r) { return r.variantId == variant->id; });
    detail.selections = filtered(selections, [&](const flow_isolation::SelectionRecord& s) { return s.variantId == variant->id; });
    detail.decisions = filtered(decisions, [&](const AdoptionDecision& d) { return d.variantId == variant->id; });
    selected = std::move(detail);
  }

  ProjectOverview overview;
  overview.workspace = ws.value();
  overview.tides = std::move(tides);
  overview.variants = variants;
  overview.graph = std::move(graph);
  for (const auto& decision : adopted) {
    overview.official.push_back(OfficialEntry{decision, adoption_decisions::describeIntegration(decision.integration)});
  }
  overview.selected = std::move(selected);
  return overview;
}

void to_json(Json& j, const VariantDetail& v) {
  j = Json::object();
  j["variant"] = v.variant;
  j["tide"] = v.tide;
  j["revisions"] = v.revisions;
  j["threads"] = v.threads;
  j["traces"] = v.traces;
  j["ratings"] = v.ratings;
  j["result"] = v.result;
  j["builds"] = v.builds;
  j["deployments"] = v.deployments;
  j["requests"] = v.requests;
  j["selections"] = v.selections;
  j["decisions"] = v.decisions;
}

void to_json(Json& j, const OfficialEntry& v) {
  j = Json::object();
  j["decision"] = v.decision;
  j["integrationLabel"] = v.integrationLabel;
}

void to_json(Json& j, const ProjectOverview& v) {
  j = Json::object();
  j["workspace"] = v.workspace;
  j["tides"] = v.tides;
  j["variants"] = v.variants;
  j["graph"] = v.graph;
  j["official"] = v.official;
  putOpt(j, "selected", v.selected);
}

}  // namespace conflux::evolution_streams
