#pragma once
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "adoption-decisions/domain/model.hpp"
#include "evolution-streams/domain/flow-graph.hpp"
#include "evolution-streams/domain/model.hpp"
#include "flow-isolation/domain/selection-record.hpp"
#include "implementation-requests/domain/model.hpp"
#include "play-feedback/domain/comment-rules.hpp"
#include "play-feedback/domain/model.hpp"
#include "play-feedback/domain/rating-rules.hpp"
#include "play-feedback/domain/trace.hpp"
#include "playable-results/domain/model.hpp"
#include "playable-results/domain/result-status.hpp"
#include "project-workspaces/domain/model.hpp"
#include "shared/json.hpp"
#include "shared/record-store.hpp"
#include "shared/result.hpp"

namespace conflux::evolution_streams {

struct OverviewDeps {
  std::shared_ptr<RecordStore<project_workspaces::ProjectWorkspace>> workspaces;
  std::shared_ptr<RecordStore<Tide>> tides;
  std::shared_ptr<RecordStore<Variant>> variants;
  std::shared_ptr<RecordStore<Revision>> revisions;
  std::shared_ptr<RecordStore<play_feedback::Comment>> comments;
  std::shared_ptr<RecordStore<play_feedback::Rating>> ratings;
  std::shared_ptr<RecordStore<adoption_decisions::AdoptionDecision>> decisions;
  std::shared_ptr<RecordStore<implementation_requests::ImplementationRequest>> requests;
  std::shared_ptr<RecordStore<flow_isolation::SelectionRecord>> selections;
  std::shared_ptr<RecordStore<playable_results::Build>> builds;
  std::shared_ptr<RecordStore<playable_results::Artifact>> artifacts;
  std::shared_ptr<RecordStore<playable_results::Deployment>> deployments;

  OverviewDeps() = default;
  template <class D>
  OverviewDeps(const D& d)  // NOLINT(google-explicit-constructor)
      : workspaces(d.workspaces),
        tides(d.tides),
        variants(d.variants),
        revisions(d.revisions),
        comments(d.comments),
        ratings(d.ratings),
        decisions(d.decisions),
        requests(d.requests),
        selections(d.selections),
        builds(d.builds),
        artifacts(d.artifacts),
        deployments(d.deployments) {}
};

/** Tide as shown to readers: legacy rows without a status read as open (`status` always set). */
using TideView = Tide;

struct VariantDetail {
  Variant variant;
  TideView tide;
  std::vector<Revision> revisions;
  std::vector<play_feedback::CommentThread> threads;
  std::vector<play_feedback::CommentTrace> traces;
  std::vector<play_feedback::BuildRatingSummary> ratings;
  playable_results::VariantResultStatus result;
  std::vector<playable_results::Build> builds;
  std::vector<playable_results::Deployment> deployments;
  std::vector<implementation_requests::ImplementationRequest> requests;
  std::vector<flow_isolation::SelectionRecord> selections;
  std::vector<adoption_decisions::AdoptionDecision> decisions;
};

/** `{ decision, integrationLabel }`. */
struct OfficialEntry {
  adoption_decisions::AdoptionDecision decision;
  std::string integrationLabel;
};

struct ProjectOverview {
  project_workspaces::ProjectWorkspace workspace;
  std::vector<TideView> tides;
  std::vector<Variant> variants;
  FlowGraph graph;
  std::vector<OfficialEntry> official;
  /** Detail for the selected graph node; always derived from the same variant id as the selection. */
  std::optional<VariantDetail> selected;
};

/**
 * Project-centred graph view plus the detail of the selected variant (CF-GRAPH-001). Read model of
 * `GET /api/projects/:code/overview`. An absent or empty `selectedVariantId` selects nothing.
 */
Result<ProjectOverview> loadProjectOverview(const OverviewDeps& deps, const std::string& projectCode,
                                            const std::optional<std::string>& selectedVariantId = std::nullopt);

void to_json(Json& j, const VariantDetail& v);
void to_json(Json& j, const OfficialEntry& v);
void to_json(Json& j, const ProjectOverview& v);

}  // namespace conflux::evolution_streams
