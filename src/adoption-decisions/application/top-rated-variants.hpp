#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "adoption-decisions/domain/model.hpp"
#include "adoption-decisions/domain/top-rated.hpp"
#include "evolution-streams/domain/model.hpp"
#include "play-feedback/domain/model.hpp"
#include "playable-results/domain/model.hpp"
#include "project-workspaces/domain/model.hpp"
#include "shared/json.hpp"
#include "shared/record-store.hpp"
#include "shared/result.hpp"

namespace conflux::adoption_decisions {

struct TopRatedView {
  std::string projectCode;
  std::string projectName;
  std::int64_t limit = 0;
  double minScore = 0;
  std::vector<TopRatedVariant> variants;
};

/** `Pick<OverviewDeps, 'workspaces' | 'tides' | 'variants' | 'revisions' | 'builds' | 'artifacts' | 'ratings' | 'decisions'>`. */
struct TopRatedDeps {
  std::shared_ptr<RecordStore<project_workspaces::ProjectWorkspace>> workspaces;
  std::shared_ptr<RecordStore<evolution_streams::Tide>> tides;
  std::shared_ptr<RecordStore<evolution_streams::Variant>> variants;
  std::shared_ptr<RecordStore<evolution_streams::Revision>> revisions;
  std::shared_ptr<RecordStore<playable_results::Build>> builds;
  std::shared_ptr<RecordStore<playable_results::Artifact>> artifacts;
  std::shared_ptr<RecordStore<play_feedback::Rating>> ratings;
  std::shared_ptr<RecordStore<AdoptionDecision>> decisions;

  TopRatedDeps() = default;
  template <class D>
  TopRatedDeps(const D& d)  // NOLINT(google-explicit-constructor)
      : workspaces(d.workspaces),
        tides(d.tides),
        variants(d.variants),
        revisions(d.revisions),
        builds(d.builds),
        artifacts(d.artifacts),
        ratings(d.ratings),
        decisions(d.decisions) {}
};

/** Read-only list of the best-rated variants of one project (CF-TOP-RATED-001). */
Result<TopRatedView> loadTopRatedVariants(const TopRatedDeps& deps, const std::string& projectCode, const TopRatedQuery& query);

void to_json(Json& j, const TopRatedView& v);

}  // namespace conflux::adoption_decisions
