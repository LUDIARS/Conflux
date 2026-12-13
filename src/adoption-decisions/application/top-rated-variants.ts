import type { OverviewDeps } from '../../evolution-streams/application/project-overview.ts';
import { requireWorkspace } from '../../project-workspaces/application/workspace-use-cases.ts';
import { ok, type Result } from '../../shared/result.ts';
import { rankTopRatedVariants, type TopRatedQuery, type TopRatedVariant } from '../domain/top-rated.ts';

export interface TopRatedView {
  readonly projectCode: string;
  readonly projectName: string;
  readonly limit: number;
  readonly minScore: number;
  readonly variants: readonly TopRatedVariant[];
}

type TopRatedDeps = Pick<OverviewDeps, 'workspaces' | 'tides' | 'variants' | 'revisions' | 'builds' | 'artifacts' | 'ratings' | 'decisions'>;

/** Read-only list of the best-rated variants of one project (CF-TOP-RATED-001). */
export async function loadTopRatedVariants(deps: TopRatedDeps, projectCode: string, query: TopRatedQuery): Promise<Result<TopRatedView>> {
  const workspace = await requireWorkspace(deps.workspaces, projectCode);
  if (!workspace.ok) return workspace;
  const [tides, variants, revisions, builds, artifacts, ratings, decisions] = await Promise.all([
    deps.tides.listByProject(projectCode),
    deps.variants.listByProject(projectCode),
    deps.revisions.listByProject(projectCode),
    deps.builds.listByProject(projectCode),
    deps.artifacts.listByProject(projectCode),
    deps.ratings.listByProject(projectCode),
    deps.decisions.listByProject(projectCode),
  ]);
  return ok({
    projectCode,
    projectName: workspace.value.name,
    limit: query.limit,
    minScore: query.minScore,
    variants: rankTopRatedVariants({ tides, variants, revisions, builds, artifacts, ratings, decisions, query }),
  });
}
