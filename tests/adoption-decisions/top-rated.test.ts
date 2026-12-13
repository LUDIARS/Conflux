import assert from 'node:assert/strict';
import { describe, it } from 'node:test';
import type { AdoptionDecision } from '../../src/adoption-decisions/domain/model.ts';
import { parseTopRatedQuery, rankTopRatedVariants } from '../../src/adoption-decisions/domain/top-rated.ts';
import type { Revision, Tide, Variant } from '../../src/evolution-streams/domain/model.ts';
import type { Rating } from '../../src/play-feedback/domain/model.ts';
import type { Artifact, Build } from '../../src/playable-results/domain/model.ts';
import { unwrap } from '../support/seed.ts';

const at = '2026-12-13T00:00:00.000Z';
const scale = { min: 1, max: 5, items: [{ key: 'fun', label: '面白さ' }] };
const tides: Tide[] = [
  { id: 't-open', projectCode: 'KD', slug: 'rush', title: '速攻', concept: 'c', status: 'open', createdAt: at },
  { id: 't-closed', projectCode: 'KD', slug: 'slow', title: '長期', concept: 'c', createdAt: at,
    status: 'closed', closure: { reason: 'r', origin: 'human', closedBy: 'd', closedAt: at } },
];
const variant = (id: string, tideId: string): Variant => ({ id, projectCode: 'KD', tideId, slug: id, title: `V ${id}`, concept: 'c', rules: [], createdAt: at });
const variants = [variant('a', 't-open'), variant('b', 't-closed'), variant('c', 't-open'), variant('d', 't-open')];
const revision = (variantId: string, commit: string, createdAt = at): Revision => ({
  id: `rev-${variantId}-${commit}`, projectCode: 'KD', tideId: 't', variantId, intent: 'i', summary: '', ruleChanges: [],
  gitRef: { branch: 'b', commit }, createdAt,
});
const build = (variantId: string, commit: string, id = `build-${variantId}-${commit}`): Build => ({
  id, projectCode: 'KD', tideId: 't', variantId, commit, origin: 'hook-reported', dedupeKey: id, state: 'succeeded',
  eventSeq: 1, requestedAt: at, updatedAt: at,
});
const artifact = (b: Build): Artifact => ({
  id: `art-${b.id}`, projectCode: 'KD', buildId: b.id, tideId: 't', variantId: b.variantId, commit: b.commit,
  platform: 'windows', delivery: 'download', uri: 'https://x', createdAt: at,
});
let ratingSeq = 0;
const rating = (b: Build, fun: number): Rating => ({
  id: `r-${++ratingSeq}`, projectCode: 'KD', tideId: 't', variantId: b.variantId, playedBuild: { buildId: b.id, commit: b.commit },
  rater: 'p', scores: { fun }, scale, source: 'cf-ui', createdAt: at,
});

describe('top-rated variants (C-27)', () => {
  const oldA = build('a', 'old');
  const curA = build('a', 'new');
  const curB = build('b', 'b1');
  const curC = build('c', 'c1');
  const builds = [oldA, curA, curB, curC];
  const revisions = [revision('a', 'old', '2026-12-01T00:00:00.000Z'), revision('a', 'new'), revision('b', 'b1'), revision('c', 'c1'), revision('d', 'd1')];
  const ratings = [
    rating(oldA, 5), rating(oldA, 5), // past build: must not count for a
    rating(curA, 5), rating(curA, 4), // (1 + 0.75) / 2 = 0.875
    rating(curB, 5), // 1.0, closed tide still listed
    rating(curC, 3), // 0.5 below default threshold
  ];
  const decisions: AdoptionDecision[] = [{
    id: 'dec-1', projectCode: 'KD', tideId: 't-open', variantId: 'a', verdict: 'held', target: { artifactIds: [] },
    reason: 'wait', decidedBy: 'auto', origin: 'system', relatedCommentIds: [], integration: { state: 'not_applicable' }, decidedAt: at,
  }];
  const input = { tides, variants, revisions, builds, artifacts: builds.map(artifact), ratings, decisions };

  it('ranks by the normalised mean of the target build ratings and keeps tide status and decision', () => {
    const ranked = rankTopRatedVariants({ ...input, query: { limit: 20, minScore: 0.75 } });
    assert.deepEqual(ranked.map((entry) => [entry.variantId, entry.averageScore, entry.ratingCount]), [['b', 1, 1], ['a', 0.875, 2]]);
    assert.equal(ranked[0]?.tideStatus, 'closed');
    assert.equal(ranked[1]?.tideSlug, 'rush');
    assert.equal(ranked[1]?.buildId, curA.id);
    assert.equal(ranked[1]?.latestDecision?.verdict, 'held');
    assert.equal(ranked[0]?.latestDecision, undefined);
  });

  it('applies the threshold and limit and never lists variants without ratings', () => {
    assert.deepEqual(rankTopRatedVariants({ ...input, query: { limit: 20, minScore: 0 } }).map((e) => e.variantId), ['b', 'a', 'c']);
    assert.deepEqual(rankTopRatedVariants({ ...input, query: { limit: 1, minScore: 0 } }).map((e) => e.variantId), ['b']);
  });

  it('parses the query with defaults and rejects out-of-range values', () => {
    assert.deepEqual(unwrap(parseTopRatedQuery(null, null)), { limit: 20, minScore: 0.75 });
    assert.deepEqual(unwrap(parseTopRatedQuery('5', '0.5')), { limit: 5, minScore: 0.5 });
    for (const [limit, min] of [['0', null], ['101', null], ['1.5', null], ['x', null], [null, '1.1'], [null, '-0.1'], [null, 'abc']] as const) {
      const result = parseTopRatedQuery(limit, min);
      assert.equal(result.ok, false);
      if (!result.ok) assert.equal(result.error.code, 'invalid_query');
    }
  });
});
