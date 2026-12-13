#include "adoption-decisions/application/top-rated-variants.hpp"

#include "project-workspaces/application/workspace-use-cases.hpp"

namespace conflux::adoption_decisions {

using project_workspaces::requireWorkspace;

Result<TopRatedView> loadTopRatedVariants(const TopRatedDeps& deps, const std::string& projectCode, const TopRatedQuery& query) {
  auto workspace = requireWorkspace(deps.workspaces, projectCode);
  if (!workspace) return workspace.failure();
  TopRatedInput input;
  input.tides = deps.tides->listByProject(projectCode);
  input.variants = deps.variants->listByProject(projectCode);
  input.revisions = deps.revisions->listByProject(projectCode);
  input.builds = deps.builds->listByProject(projectCode);
  input.artifacts = deps.artifacts->listByProject(projectCode);
  input.ratings = deps.ratings->listByProject(projectCode);
  input.decisions = deps.decisions->listByProject(projectCode);
  input.query = query;
  TopRatedView view;
  view.projectCode = projectCode;
  view.projectName = workspace.value().name;
  view.limit = query.limit;
  view.minScore = query.minScore;
  view.variants = rankTopRatedVariants(input);
  return view;
}

void to_json(Json& j, const TopRatedView& v) {
  j = Json::object();
  j["projectCode"] = v.projectCode;
  j["projectName"] = v.projectName;
  j["limit"] = v.limit;
  j["minScore"] = jsonNumber(v.minScore);
  j["variants"] = v.variants;
}

}  // namespace conflux::adoption_decisions
