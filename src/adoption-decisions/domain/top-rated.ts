import { targetCommitOf } from '../../evolution-streams/domain/flow-rules.ts';
import { tideStatus, type Revision, type Tide, type TideStatus, type Variant } from '../../evolution-streams/domain/model.ts';
import type { Rating } from '../../play-feedback/domain/model.ts';
import type { Artifact, Build } from '../../playable-results/domain/model.ts';
import { variantResultStatus } from '../../playable-results/domain/result-status.ts';
import { fail, ok, type Result } from '../../shared/result.ts';
import { collectAdoptionEvidence } from './adoption-evidence.ts';
import { effectiveDecisions } from './decision-history.ts';
import type { AdoptionDecision } from './model.ts';
import { contract } from '#augur-contract-runtime'; /* augur-inject:import:68467aca */
import augurContract_4eba54cd from '../../../contracts/rank-top-rated.contract.ts'; /* augur-inject:contract-predicate:37589fe2 */

export const TOP_RATED_DEFAULT_LIMIT = 20;
export const TOP_RATED_MAX_LIMIT = 100;
export const TOP_RATED_DEFAULT_MIN_SCORE = 0.75;

export interface TopRatedQuery {
  readonly limit: number;
  readonly minScore: number;
}

export interface TopRatedVariant {
  readonly variantId: string;
  readonly variantSlug: string;
  readonly variantTitle: string;
  readonly tideId: string;
  readonly tideSlug: string;
  readonly tideTitle: string;
  readonly tideStatus: TideStatus;
  readonly targetCommit: string;
  readonly buildId: string;
  /** Mean of each rating normalised to 0..1 by its stored scale (same rule as autonomous adoption). */
  readonly averageScore: number;
  readonly ratingCount: number;
  readonly latestDecision?: {
    readonly id: string;
    readonly verdict: AdoptionDecision['verdict'];
    readonly origin: 'human' | 'ai' | 'system';
    readonly decidedBy: string;
    readonly reason: string;
    readonly decidedAt: string;
  };
}

/** Parses `limit` / `min_score` query values; absent values take the defaults. */
export function parseTopRatedQuery(limit: string | null, minScore: string | null): Result<TopRatedQuery> {
  const parsedLimit = limit === null || limit === '' ? TOP_RATED_DEFAULT_LIMIT : Number(limit);
  const parsedMin = minScore === null || minScore === '' ? TOP_RATED_DEFAULT_MIN_SCORE : Number(minScore);
  if (!Number.isInteger(parsedLimit) || parsedLimit < 1 || parsedLimit > TOP_RATED_MAX_LIMIT) {
    return fail('invalid_query', `limit は 1〜${TOP_RATED_MAX_LIMIT} の整数で指定してください`);
  }
  if (!Number.isFinite(parsedMin) || parsedMin < 0 || parsedMin > 1) {
    return fail('invalid_query', 'min_score は 0〜1 の数で指定してください');
  }
  return ok({ limit: parsedLimit, minScore: parsedMin });
}

/**
 * Variants whose target version (latest recorded commit, its latest build) carries valid ratings,
 * best first (CF-TOP-RATED-001). Ratings count only when they were given to that exact playable
 * build and fit their stored scale, as in autonomous adoption; variants without any are left out.
 */
export function rankTopRatedVariants(input: {
  readonly tides: readonly Tide[];
  readonly variants: readonly Variant[];
  readonly revisions: readonly Revision[];
  readonly builds: readonly Build[];
  readonly artifacts: readonly Artifact[];
  readonly ratings: readonly Rating[];
  readonly decisions: readonly AdoptionDecision[];
  readonly query: TopRatedQuery;
}): readonly TopRatedVariant[] {
  const tideById = new Map(input.tides.map((tide) => [tide.id, tide] as const));
  const effective = effectiveDecisions(input.decisions);
  const ranked: TopRatedVariant[] = [];
  for (const variant of input.variants) {
    const tide = tideById.get(variant.tideId);
    const commit = targetCommitOf(input.revisions, variant.id);
    if (!tide || !commit) continue;
    const status = variantResultStatus({ variantId: variant.id, targetCommit: commit, builds: input.builds, artifacts: input.artifacts });
    const { metrics } = collectAdoptionEvidence(status, [], input.ratings);
    if (!status.targetBuild || metrics.ratingCount === 0 || metrics.ratingScore === undefined) continue;
    if (metrics.ratingScore < input.query.minScore) continue;
    const decision = effective.get(variant.id);
    ranked.push({
      variantId: variant.id,
      variantSlug: variant.slug,
      variantTitle: variant.title,
      tideId: tide.id,
      tideSlug: tide.slug,
      tideTitle: tide.title,
      tideStatus: tideStatus(tide),
      targetCommit: commit,
      buildId: status.targetBuild.id,
      averageScore: metrics.ratingScore,
      ratingCount: metrics.ratingCount,
      ...(decision ? {
        latestDecision: {
          id: decision.id,
          verdict: decision.verdict,
          origin: decision.origin ?? 'human',
          decidedBy: decision.decidedBy,
          reason: decision.reason,
          decidedAt: decision.decidedAt,
        },
      } : {}),
    });
  }
  ranked.sort((a, b) => b.averageScore - a.averageScore || b.ratingCount - a.ratingCount
    || (a.variantId < b.variantId ? -1 : a.variantId > b.variantId ? 1 : 0));
  return ranked.slice(0, input.query.limit);
}
// @ts-expect-error augur-inject
rankTopRatedVariants = contract(rankTopRatedVariants, { ...augurContract_4eba54cd, contractId: 'C-27', mode: 'observe', sample: 1, where: 'src/adoption-decisions/domain/top-rated.ts:61', rule: 'contract-wrap', id: '4eba54cd' }); /* augur-inject:contract-wrap:4eba54cd */
