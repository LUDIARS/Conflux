import { loadTopRatedVariants } from '../../../adoption-decisions/application/top-rated-variants.ts';
import { parseTopRatedQuery } from '../../../adoption-decisions/domain/top-rated.ts';
import { closeTide } from '../../../evolution-streams/application/tide-closure.ts';
import { withTideStatus } from '../../../evolution-streams/domain/model.ts';
import { validateSlug } from '../../../evolution-streams/domain/slug.ts';
import { requireWorkspace } from '../../../project-workspaces/application/workspace-use-cases.ts';
import { ok } from '../../../shared/result.ts';
import type { AppDeps } from '../app-deps.ts';
import { checkHookToken } from '../hook-auth.ts';
import { BadRequestError, readJson, str } from '../request-parsing.ts';
import { resultResponse } from '../responses.ts';
import type { Router } from '../router.ts';

/** Tide lifecycle (CF-TIDE-CLOSE-001) and the top-rated variant list (CF-TOP-RATED-001). */
export function registerTideApi(router: Router, deps: AppDeps): void {
  router.add('POST', '/api/projects/:code/tides/:slug/close', async (req, params) => {
    const denied = checkHookToken(req, deps);
    if (denied) return denied;
    const slug = validateSlug('潮流', params.slug as string);
    if (!slug.ok) throw new BadRequestError(slug.error.message);
    const body = readJson(req);
    const origin = str(body, 'origin');
    if (origin !== 'human' && origin !== 'ai' && origin !== 'system') throw new BadRequestError('origin must be human|ai|system');
    const result = await closeTide(deps, params.code as string, slug.value, {
      reason: str(body, 'reason'),
      origin,
      closedBy: str(body, 'closedBy'),
    });
    if (!result.ok) return resultResponse(result);
    const { tide, kind } = result.value;
    return resultResponse(ok({ tide, closure: tide.closure, alreadyClosed: kind === 'already_closed' }));
  });

  router.add('GET', '/api/projects/:code/tides', async (_req, params) => {
    const code = params.code as string;
    const workspace = await requireWorkspace(deps.workspaces, code);
    if (!workspace.ok) return resultResponse(workspace);
    return resultResponse(ok({ tides: (await deps.tides.listByProject(code)).map(withTideStatus) }));
  });

  router.add('GET', '/api/projects/:code/variants/top-rated', async (req, params) => {
    const query = parseTopRatedQuery(req.query.get('limit'), req.query.get('min_score'));
    if (!query.ok) return resultResponse(query);
    return resultResponse(await loadTopRatedVariants(deps, params.code as string, query.value));
  });
}
