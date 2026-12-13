import assert from 'node:assert/strict';
import { it } from 'node:test';
import { createApp } from '../../src/adapters/http/create-app.ts';
import type { HttpRequest } from '../../src/adapters/http/http-types.ts';
import { deliverDueSignals } from '../../src/cc-management-feed/application/signal-use-cases.ts';
import { recordRevision } from '../../src/evolution-streams/application/flow-use-cases.ts';
import { rateVariant } from '../../src/play-feedback/application/feedback-use-cases.ts';
import { COMMIT_A, HOOK_TOKEN, testDeps } from '../support/fixtures.ts';
import { seedPlayableBuild, seedProject, unwrap } from '../support/seed.ts';

const closePath = (slug: string, code = 'KD') => `/api/projects/${code}/tides/${slug}/close`;
const closure = { reason: '試遊で手応えが無い', origin: 'ai', closedBy: 'calliope' };

function request(method: string, path: string, body?: object, token = HOOK_TOKEN, query = ''): HttpRequest {
  return {
    method, path, query: new URLSearchParams(query),
    headers: token ? { authorization: `Bearer ${token}` } : {},
    body: body === undefined ? '' : JSON.stringify(body),
  };
}

it('protects tide closing with the hook token', async () => {
  const { deps } = testDeps();
  await seedProject(deps);
  const app = createApp(deps);
  assert.equal((await app.handle(request('POST', closePath('rush'), closure, ''))).status, 401);
  assert.equal((await app.handle(request('POST', closePath('rush'), closure, 'wrong'))).status, 401);
  assert.equal((await createApp({ ...deps, hookToken: undefined }).handle(request('POST', closePath('rush'), closure))).status, 503);
  assert.equal((await deps.tides.listByProject('KD'))[0]?.status, 'open');
});

it('closes a tide once, keeps the first closure and notifies Cc once', async () => {
  const { deps, gateways } = testDeps();
  const seeded = await seedProject(deps);
  const app = createApp(deps);
  const first = await app.handle(request('POST', closePath('rush'), closure));
  assert.equal(first.status, 200);
  const body = JSON.parse(first.body);
  assert.equal(body.alreadyClosed, false);
  assert.equal(body.tide.status, 'closed');
  assert.deepEqual({ ...body.closure, closedAt: undefined }, { ...closure, closedAt: undefined });

  const again = await app.handle(request('POST', closePath('rush'), { reason: '別の理由', origin: 'human', closedBy: 'director' }));
  assert.equal(again.status, 200);
  assert.equal(JSON.parse(again.body).alreadyClosed, true);
  assert.deepEqual(JSON.parse(again.body).closure, body.closure);
  assert.deepEqual((await deps.tides.get(seeded.tide.id))?.closure, body.closure);

  await deliverDueSignals(deps);
  const sent = gateways.calls.management.filter((signal) => signal.kind === 'tide-closed');
  assert.deepEqual(sent.map((s) => [s.eventKey, s.targetKey, s.origin]), [[`cf:tide-closed:${seeded.tide.id}`, `tide/${seeded.tide.id}`, 'ai']]);
  assert.match(sent[0]?.summary ?? '', /速攻.*試遊で手応えが無い/);
});

it('answers 404 for unknown tides or projects and 400 for reserved slugs or bad bodies', async () => {
  const { deps } = testDeps();
  await seedProject(deps);
  const app = createApp(deps);
  const status = async (path: string, body: object) => {
    const response = await app.handle(request('POST', path, body));
    return [response.status, JSON.parse(response.body).error];
  };
  assert.deepEqual(await status(closePath('nothing'), closure), [404, 'tide_not_found']);
  assert.deepEqual(await status(closePath('rush', 'XX'), closure), [404, 'project_not_found']);
  assert.deepEqual(await status(closePath('main'), closure), [400, 'bad_request']);
  assert.deepEqual(await status(closePath('Bad_Slug'), closure), [400, 'bad_request']);
  assert.deepEqual(await status(closePath('rush'), { ...closure, origin: 'robot' }), [400, 'bad_request']);
  assert.deepEqual(await status(closePath('rush'), { ...closure, reason: '' }), [400, 'invalid_closure']);
  assert.deepEqual(await status(closePath('rush'), { ...closure, reason: 'x'.repeat(2001) }), [400, 'invalid_closure']);
  assert.deepEqual(await status(closePath('rush'), { reason: 'r', origin: 'ai' }), [400, 'bad_request']);
  assert.equal((await deps.tides.listByProject('KD'))[0]?.status, 'open');
});

it('refuses new proposals to a closed tide, replays old ones and frees capacity', async () => {
  const { deps } = testDeps();
  await seedProject(deps);
  const app = createApp(deps);
  const handle = (method: string, path: string, body?: object) => app.handle(request(method, path, body));
  assert.equal((await handle('PUT', '/api/projects/KD/autonomous-adoption/policy', { maxActiveVariants: 2 })).status, 200);
  const proposal = { projectCode: 'KD', proposalId: 'di-1', title: 'T', summary: 'S', origin: 'ai', targetTide: 'rush' };
  const created = await handle('POST', '/api/hooks/proposals', proposal);
  assert.equal(created.status, 201);
  // rush now holds the seeded variant and the proposal: capacity 2 is full.
  assert.equal((await handle('POST', '/api/hooks/proposals', { ...proposal, proposalId: 'di-2', targetTide: 'other' })).status, 409);

  assert.equal((await handle('POST', closePath('rush'), closure)).status, 200);
  const refused = await handle('POST', '/api/hooks/proposals', { ...proposal, proposalId: 'di-3' });
  assert.equal(refused.status, 409);
  assert.equal(JSON.parse(refused.body).error, 'tide_closed');
  const replay = await handle('POST', '/api/hooks/proposals', proposal);
  assert.equal(replay.status, 200);
  assert.equal(JSON.parse(replay.body).variant.id, JSON.parse(created.body).variant.id);

  const status = JSON.parse((await handle('GET', '/api/projects/KD/autonomous-adoption')).body);
  assert.equal(status.activeCount, 0);
  assert.equal((await handle('POST', '/api/hooks/proposals', { ...proposal, proposalId: 'di-2', targetTide: 'other' })).status, 201);
});

it('shows tide status in the tide list, overview and Web UI, treating legacy rows as open', async () => {
  const { deps } = testDeps();
  const seeded = await seedProject(deps);
  const { status: _omit, ...legacy } = { ...seeded.tide, id: 'tide-legacy', slug: 'legacy', title: '旧潮流' };
  await deps.tides.put(legacy);
  const app = createApp(deps);
  assert.equal((await app.handle(request('POST', closePath('rush'), closure))).status, 200);

  const listed = JSON.parse((await app.handle(request('GET', '/api/projects/KD/tides', undefined, ''))).body);
  assert.deepEqual(listed.tides.map((t: { slug: string; status: string }) => [t.slug, t.status]), [['rush', 'closed'], ['legacy', 'open']]);
  assert.equal(listed.tides[0].closure.reason, closure.reason);
  const overview = JSON.parse((await app.handle(request('GET', '/api/projects/KD/overview', undefined, ''))).body);
  assert.deepEqual(overview.tides.map((t: { status: string }) => t.status), ['closed', 'open']);
  assert.ok(overview.graph.nodes.some((n: { id: string; closed?: boolean }) => n.id === seeded.tide.id && n.closed === true));

  const html = (await app.handle(request('GET', '/projects/KD', undefined, '', `variant=${seeded.variant.id}&view=detail`))).body;
  assert.match(html, /閉じた潮流/);
  assert.match(html, /閉じた理由: 試遊で手応えが無い/);
  assert.match(html, /data-tide-closed="true"/);
  assert.match(html, /この潮流は閉じています/);
  assert.match(html, /href="\/projects\/KD\/top-rated"/);
});

it('lists top-rated variants over HTTP and on their own page', async () => {
  const { deps } = testDeps();
  const seeded = await seedProject(deps);
  const variantId = seeded.variant.id;
  unwrap(await recordRevision(deps, {
    projectCode: 'KD', variantId, intent: 'i', summary: '', ruleChanges: [], gitRef: { branch: 'b', commit: COMMIT_A },
  }));
  const build = await seedPlayableBuild(deps, seeded, COMMIT_A);
  const rate = (fun: number, fit: number) => rateVariant(deps, { projectCode: 'KD', variantId, playedBuildId: build.id, rater: 'p', scores: { fun, fit } });
  unwrap(await rate(5, 5));
  unwrap(await rate(4, 4));
  const app = createApp(deps);
  const get = (query: string) => app.handle(request('GET', '/api/projects/KD/variants/top-rated', undefined, '', query));

  const listed = JSON.parse((await get('')).body);
  assert.equal(listed.limit, 20);
  assert.equal(listed.minScore, 0.75);
  assert.equal(listed.variants.length, 1);
  assert.equal(listed.variants[0].variantId, variantId);
  assert.equal(listed.variants[0].averageScore, 0.875);
  assert.equal(listed.variants[0].ratingCount, 2);
  assert.equal(listed.variants[0].tideSlug, 'rush');
  assert.equal(listed.variants[0].tideStatus, 'open');
  assert.equal(JSON.parse((await get('min_score=0.9')).body).variants.length, 0);
  const bad = await get('limit=0');
  assert.equal(bad.status, 400);
  assert.equal(JSON.parse(bad.body).error, 'invalid_query');
  assert.equal((await app.handle(request('GET', '/api/projects/XX/variants/top-rated', undefined, ''))).status, 404);

  const page = await app.handle(request('GET', '/projects/KD/top-rated', undefined, ''));
  assert.equal(page.status, 200);
  assert.match(page.body, /評価の高い実装/);
  assert.match(page.body, /87\.5%/);
  assert.match(page.body, new RegExp(`variant=${variantId}`));
});
