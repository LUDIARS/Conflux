// Deterministic HTTP scenario for the Conflux parity harness.
//
// Drives a running Conflux over HTTP (node:http, so Host/Origin and raw bodies are under our
// control and redirects are not followed) and records every exchange. Ids returned by the
// service are carried forward from response bodies / Location headers; everything else is a
// fixed literal, so two runs differ only in generated ids and timestamps.
import { request as httpRequest } from 'node:http';

const P = 'PARITY';
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));

/** Commits (hex, 7..40). "baddad..." is refused by fake-cc's build route. */
const C = {
  fast: 'a1b2c3d4e5f60718293a',
  slow: 'b2c3d4e5f6a7',
  trade: 'baddad000001',
  auto: 'c5c5c5c5c5c5',
  form: 'd6d6d6d6d6d6',
  orphan: 'e7e7e7e7e7e7',
};

function send({ port, method, path, headers, body, setHost = true }) {
  return new Promise((resolve, reject) => {
    const req = httpRequest({ host: '127.0.0.1', port, method, path, headers, setHost, agent: false }, (res) => {
      const chunks = [];
      res.on('data', (c) => chunks.push(c));
      res.on('end', () => resolve({ status: res.statusCode, headers: res.headers, text: Buffer.concat(chunks).toString('utf8') }));
      res.on('error', reject);
    });
    let settled = false;
    req.on('response', () => { settled = true; });
    // A server that answers early (413) may reset the connection while we still write; the
    // response already received wins.
    req.on('error', (error) => { if (!settled) reject(error); });
    if (body !== undefined) req.end(body);
    else req.end();
  });
}

/**
 * Runs the scenario against `http://127.0.0.1:<port>`. Returns the exchange list.
 * `hookToken` must equal the service's CONFLUX_HOOK_TOKEN.
 */
export async function runScenario({ port, hookToken, gapMs = 3, withUi = false }) {
  const exchanges = [];
  const self = `127.0.0.1:${port}`;
  const HOOK = { authorization: `Bearer ${hookToken}` };

  /**
   * One exchange. opts: json (object or raw string), form (object -> urlencoded), raw (string),
   * headers (extra request headers; `host: null` sends no Host header), expect (status).
   */
  async function x(name, method, path, opts = {}) {
    const headers = {};
    let body;
    let recordedBody;
    if (opts.json !== undefined) {
      headers['content-type'] = 'application/json';
      body = typeof opts.json === 'string' ? opts.json : JSON.stringify(opts.json);
      recordedBody = opts.json;
    } else if (opts.form !== undefined) {
      headers['content-type'] = 'application/x-www-form-urlencoded';
      body = new URLSearchParams(opts.form).toString();
      recordedBody = body;
    } else if (opts.raw !== undefined) {
      headers['content-type'] = opts.rawType ?? 'application/json';
      body = opts.raw;
      recordedBody = opts.raw.length > 4096 ? `<${opts.raw.length} bytes>` : opts.raw;
    }
    Object.assign(headers, opts.headers ?? {});
    let setHost = true;
    if (headers.host === null) {
      delete headers.host;
      setHost = false;
    } else if (headers.host === undefined) {
      headers.host = self;
    }
    if (body !== undefined) headers['content-length'] = String(Buffer.byteLength(body));
    const res = await send({ port, method, path, headers, body, setHost });
    const contentType = res.headers['content-type'] ?? null;
    let parsed = res.text;
    if (contentType && contentType.includes('application/json') && res.text.length > 0) {
      try {
        parsed = JSON.parse(res.text);
      } catch {
        parsed = res.text;
      }
    }
    const shownHeaders = {};
    for (const [k, v] of Object.entries(headers)) {
      if (k === 'content-length') continue;
      if (k === 'host' && v === self) continue;
      shownHeaders[k] = v;
    }
    const exchange = {
      i: exchanges.length + 1,
      name,
      request: { method, path, headers: shownHeaders, ...(recordedBody !== undefined ? { body: recordedBody } : {}) },
      expect: opts.expect ?? null,
      response: {
        status: res.status,
        contentType,
        ...(res.headers.location !== undefined ? { location: res.headers.location } : {}),
        body: parsed,
      },
    };
    exchanges.push(exchange);
    // Distinct millisecond timestamps keep every createdAt-based ordering deterministic.
    await sleep(gapMs);
    return { status: res.status, json: typeof parsed === 'object' ? parsed : undefined, text: res.text, location: res.headers.location };
  }

  const variantFromLocation = (loc) => new URL(loc ?? '/', 'http://x').searchParams.get('variant') ?? undefined;
  const dedupe = (variantId, commit) => `cf-build:${P}:${variantId}:${commit}`;
  const mainline = (tide, variant) => `evolution/${tide}/${variant}/main`;
  /** Follows a form-post redirect and records the page it lands on. */
  const follow = async (name, r) => (r.location ? x(`${name} -> GET Location`, 'GET', r.location, { expect: 200 }) : undefined);

  // ---------------------------------------------------------------- health / index / admission
  await x('health', 'GET', '/health', { expect: 200 });
  if (withUi) await x('ui: index (empty)', 'GET', '/', { expect: 200 });
  await x('admission: unknown Host', 'GET', '/health', { headers: { host: 'evil.example' }, expect: 403 });
  await x('admission: Host with wrong port', 'GET', '/health', { headers: { host: '127.0.0.1:1' }, expect: 403 });
  await x('admission: no Host header (HTTP/1.1 parser)', 'GET', '/health', { headers: { host: null }, expect: 400 });
  await x('admission: localhost Host', 'GET', '/health', { headers: { host: `localhost:${port}` }, expect: 200 });
  await x('admission: [::1] Host', 'GET', '/health', { headers: { host: `[::1]:${port}` }, expect: 200 });
  await x('admission: foreign Origin', 'POST', `/api/projects/${P}/tides`, { json: { slug: 'x', title: 'x', concept: 'x' }, headers: { origin: 'http://evil.example' }, expect: 403 });
  await x('admission: null Origin', 'GET', `/api/projects/${P}/tides`, { headers: { origin: 'null' }, expect: 403 });
  await x('routing: unknown path', 'GET', '/api/nope', { expect: 404 });
  await x('routing: unknown api path', 'GET', '/api/projects', { expect: 404 });
  await x('routing: wrong method on PUT route', 'GET', `/api/projects/${P}`, { expect: 404 });
  await x('routing: DELETE', 'DELETE', `/api/projects/${P}`, { expect: 404 });
  await x('routing: POST /health', 'POST', '/health', { json: {}, expect: 404 });
  await x('routing: HEAD /health', 'HEAD', '/health', { expect: 404 });
  await x('routing: trailing slash /health/', 'GET', '/health/', { expect: 200 });

  // ---------------------------------------------------------------- workspaces
  const workspace = {
    name: 'Parity Game',
    ccProjectCode: P,
    spawnDestinations: [
      { id: 'studio', kind: 'subsidiary', label: 'Studio', address: { subsidiaryId: 'sub-1' } },
      { id: 'discord', kind: 'discord', label: 'Discord #dev', address: { guildId: 'g-1', channelId: 'c-1' } },
    ],
    build: { triggers: [], platforms: [] },
    deploy: { environments: ['試遊', 'staging'], managerRoles: ['manager'] },
    debugIntake: true,
  };
  await x('workspace: create', 'PUT', `/api/projects/${P}`, { json: workspace, expect: 200 });
  await x('workspace: update (rename)', 'PUT', `/api/projects/${P}`, { json: { ...workspace, name: '  Parity Game (renamed)  ' }, expect: 200 });
  await x('workspace: OTHER (Cc missing code, no manager roles)', 'PUT', '/api/projects/OTHER', {
    json: { name: 'Other', ccProjectCode: 'OTHER', debugIntake: true, spawnDestinations: [] },
    expect: 200,
  });
  await x('workspace: NOFLOW', 'PUT', '/api/projects/NOFLOW', { json: { name: 'No Flow', ccProjectCode: 'NOFLOW', debugIntake: true }, expect: 200 });
  await x('workspace: NOFIELD', 'PUT', '/api/projects/NOFIELD', {
    json: {
      name: 'Legacy',
      ccProjectCode: 'NOFIELD',
      branchNaming: { evolutionPrefix: 'evo', workPrefix: 'work', mainline: 'variant-is-mainline' },
      ratingScale: { min: 0, max: 10, items: [{ key: 'fun', label: 'Fun' }, { key: 'clarity', label: 'Clarity' }] },
      build: { triggers: ['work-branch-submitted'], platforms: ['win', 'mac'] },
    },
    expect: 200,
  });
  await x('workspace: missing name -> 400', 'PUT', '/api/projects/BAD1', { json: { ccProjectCode: 'X' }, expect: 400 });
  await x('workspace: build not object -> 400', 'PUT', '/api/projects/BAD2', { json: { name: 'n', ccProjectCode: 'X', build: 'web' }, expect: 400 });
  await x('workspace: invalid project code -> 422', 'PUT', '/api/projects/9bad', { json: { name: 'n', ccProjectCode: 'X' }, expect: 422 });
  await x('workspace: blank name -> 422', 'PUT', '/api/projects/BAD3', { json: { name: '   ', ccProjectCode: 'X' }, expect: 422 });
  await x('workspace: invalid rating scale -> 422', 'PUT', '/api/projects/BAD4', { json: { name: 'n', ccProjectCode: 'X', ratingScale: { min: 5, max: 1, items: [] } }, expect: 422 });
  await x('workspace: destination missing address -> 422', 'PUT', '/api/projects/BAD5', {
    json: { name: 'n', ccProjectCode: 'X', spawnDestinations: [{ id: 'd', kind: 'slack', label: 'S', address: { workspaceId: 'w' } }] },
    expect: 422,
  });
  await x('workspace: bad branch naming -> 422', 'PUT', '/api/projects/BAD6', {
    json: { name: 'n', ccProjectCode: 'X', branchNaming: { evolutionPrefix: 'same', workPrefix: 'same', mainline: 'suffix-main' } },
    expect: 422,
  });
  await x('workspace: unknown build trigger -> 422', 'PUT', '/api/projects/BAD7', { json: { name: 'n', ccProjectCode: 'X', build: { triggers: ['nightly'], platforms: [] } }, expect: 422 });
  await x('workspace: duplicate deploy env -> 422', 'PUT', '/api/projects/BAD8', { json: { name: 'n', ccProjectCode: 'X', deploy: { environments: ['a', 'a'], managerRoles: [] } }, expect: 422 });
  await x('workspace: malformed JSON -> 400', 'PUT', `/api/projects/${P}`, { raw: '{"name": "broken', expect: 400 });
  await x('workspace: JSON array -> 400', 'PUT', `/api/projects/${P}`, { raw: '[1,2]', expect: 400 });
  await x('workspace: empty body -> 400', 'PUT', `/api/projects/${P}`, { raw: '', expect: 400 });
  await x('oversized body -> 413', 'PUT', `/api/projects/${P}`, { raw: `{"name":"${'x'.repeat(1_000_100)}"}`, expect: 413 });

  await x('overview before refresh', 'GET', `/api/projects/${P}/overview`, { expect: 200 });
  await x('flow refresh: PARITY (enabled)', 'POST', `/api/projects/${P}/flow-status/refresh`, { expect: 200 });
  await x('flow refresh: OTHER (missing in Cc)', 'POST', '/api/projects/OTHER/flow-status/refresh', { expect: 200 });
  await x('flow refresh: NOFLOW (disabled)', 'POST', '/api/projects/NOFLOW/flow-status/refresh', { expect: 200 });
  await x('flow refresh: NOFIELD (field undeployed)', 'POST', '/api/projects/NOFIELD/flow-status/refresh', { expect: 200 });
  await x('flow refresh: unknown project -> 404', 'POST', '/api/projects/NOPE/flow-status/refresh', { expect: 404 });
  if (withUi) await x('ui: index (4 projects)', 'GET', '/', { expect: 200 });

  // ---------------------------------------------------------------- tides
  const combat = (await x('tide: create combat', 'POST', `/api/projects/${P}/tides`, { json: { slug: 'combat', title: '戦闘', concept: '戦闘テンポを見直す' }, expect: 201 })).json;
  const economy = (await x('tide: create economy', 'POST', `/api/projects/${P}/tides`, { json: { slug: 'economy', title: '経済', concept: '交易と資源' }, expect: 201 })).json;
  await x('tide: create dead-end', 'POST', `/api/projects/${P}/tides`, { json: { slug: 'dead-end', title: '行き止まり', concept: '閉じる予定' }, expect: 201 });
  await x('tide: allowed own Origin', 'POST', `/api/projects/${P}/tides`, { json: { slug: 'origin-ok', title: 'Origin', concept: 'own origin is allowed' }, headers: { origin: `http://${self}` }, expect: 201 });
  await x('tide: duplicate -> 409', 'POST', `/api/projects/${P}/tides`, { json: { slug: 'combat', title: 'x', concept: 'x' }, expect: 409 });
  await x('tide: invalid slug -> 422', 'POST', `/api/projects/${P}/tides`, { json: { slug: 'Bad Slug', title: 'x', concept: 'x' }, expect: 422 });
  await x('tide: reserved slug main -> 422', 'POST', `/api/projects/${P}/tides`, { json: { slug: 'main', title: 'x', concept: 'x' }, expect: 422 });
  await x('tide: blank title -> 422', 'POST', `/api/projects/${P}/tides`, { json: { slug: 'blank', title: ' ', concept: 'x' }, expect: 422 });
  await x('tide: non-string title -> 400', 'POST', `/api/projects/${P}/tides`, { json: { slug: 'num', title: 5, concept: 'x' }, expect: 400 });
  await x('tide: unknown project -> 404', 'POST', '/api/projects/NOPE/tides', { json: { slug: 'combat', title: 'x', concept: 'x' }, expect: 404 });
  await x('tides: list', 'GET', `/api/projects/${P}/tides`, { expect: 200 });
  await x('tides: list unknown project -> 404', 'GET', '/api/projects/NOPE/tides', { expect: 404 });

  // ---------------------------------------------------------------- variants
  const fast = (await x('variant: create fast', 'POST', `/api/projects/${P}/variants`, {
    json: { tideId: combat.id, slug: 'fast', title: '高速戦闘', concept: 'テンポを上げる', rules: [{ key: 'hp', text: '100' }, { key: 'speed', text: '5' }] },
    expect: 201,
  })).json;
  const slow = (await x('variant: create slow (branched from fast)', 'POST', `/api/projects/${P}/variants`, {
    json: { tideId: combat.id, slug: 'slow', title: '重厚戦闘', concept: '一撃を重く', rules: [{ key: 'hp', text: '100' }], branchedFromVariantId: fast.id, branchedFromCommit: C.fast },
    expect: 201,
  })).json;
  const trade = (await x('variant: create trade', 'POST', `/api/projects/${P}/variants`, {
    json: { tideId: economy.id, slug: 'trade', title: '交易', concept: '交易所を足す' },
    expect: 201,
  })).json;
  const auto = (await x('variant: create auto', 'POST', `/api/projects/${P}/variants`, {
    json: { tideId: combat.id, slug: 'auto', title: '自動採否用', concept: '自動採否の対象', rules: [{ key: 'combo', text: 'on' }] },
    expect: 201,
  })).json;
  await x('variant: duplicate -> 409', 'POST', `/api/projects/${P}/variants`, { json: { tideId: combat.id, slug: 'fast', title: 'x', concept: 'x' }, expect: 409 });
  await x('variant: unknown tide -> 404', 'POST', `/api/projects/${P}/variants`, { json: { tideId: 'tide_missing', slug: 'x', title: 'x', concept: 'x' }, expect: 404 });
  await x('variant: tide of another project -> 404', 'POST', '/api/projects/OTHER/variants', { json: { tideId: combat.id, slug: 'x', title: 'x', concept: 'x' }, expect: 404 });
  await x('variant: unknown parent -> 404', 'POST', `/api/projects/${P}/variants`, { json: { tideId: combat.id, slug: 'orphan', title: 'x', concept: 'x', branchedFromVariantId: 'variant_missing' }, expect: 404 });
  await x('variant: duplicate rule key -> 422', 'POST', `/api/projects/${P}/variants`, { json: { tideId: combat.id, slug: 'dup', title: 'x', concept: 'x', rules: [{ key: 'a', text: '1' }, { key: 'a', text: '2' }] }, expect: 422 });
  await x('variant: malformed rules -> 400', 'POST', `/api/projects/${P}/variants`, { json: { tideId: combat.id, slug: 'bad', title: 'x', concept: 'x', rules: [{ key: 1 }] }, expect: 400 });
  await x('variant: missing tideId -> 400', 'POST', `/api/projects/${P}/variants`, { json: { slug: 'bad', title: 'x', concept: 'x' }, expect: 400 });

  // ---------------------------------------------------------------- revisions (+ flow build trigger)
  await x('revision: fast other branch with commit (skipped)', 'POST', `/api/projects/${P}/variants/${fast.id}/revisions`, {
    json: { intent: '別ブランチ', ruleChanges: [], branch: 'feature/combat/fast/tune-hp', commit: '0123456789ab' },
    expect: 201,
  });
  const revFast = (await x('revision: fast mainline with commit (build requested)', 'POST', `/api/projects/${P}/variants/${fast.id}/revisions`, {
    json: { intent: 'HP を上げる', summary: '序盤の死に過ぎ対策', ruleChanges: [{ key: 'hp', before: '100', after: '120' }], branch: mainline('combat', 'fast'), commit: C.fast },
    expect: 201,
  })).json;
  const buildFast = revFast?.build?.build;
  await x('revision: fast same commit again (existing build)', 'POST', `/api/projects/${P}/variants/${fast.id}/revisions`, {
    json: { intent: '再記録', ruleChanges: [], branch: mainline('combat', 'fast'), commit: C.fast },
    expect: 201,
  });
  await x('revision: fast work branch, no commit (skipped)', 'POST', `/api/projects/${P}/variants/${fast.id}/revisions`, {
    json: { intent: '作業中', summary: '', ruleChanges: [{ key: 'guard', after: 'on' }], branch: 'feature/combat/fast/tune-hp' },
    expect: 201,
  });
  await x('revision: rule conflict -> 409', 'POST', `/api/projects/${P}/variants/${fast.id}/revisions`, { json: { intent: 'x', ruleChanges: [{ key: 'hp', before: '999', after: '1' }], branch: 'b' }, expect: 409 });
  await x('revision: empty change -> 422', 'POST', `/api/projects/${P}/variants/${fast.id}/revisions`, { json: { intent: 'x', ruleChanges: [{ key: 'nope' }], branch: 'b' }, expect: 422 });
  await x('revision: blank intent -> 422', 'POST', `/api/projects/${P}/variants/${fast.id}/revisions`, { json: { intent: ' ', branch: 'b' }, expect: 422 });
  await x('revision: missing branch -> 400', 'POST', `/api/projects/${P}/variants/${fast.id}/revisions`, { json: { intent: 'x' }, expect: 400 });
  await x('revision: malformed ruleChanges -> 400', 'POST', `/api/projects/${P}/variants/${fast.id}/revisions`, { json: { intent: 'x', branch: 'b', ruleChanges: 'hp' }, expect: 400 });
  await x('revision: variant of wrong project -> 404', 'POST', `/api/projects/OTHER/variants/${fast.id}/revisions`, { json: { intent: 'x', branch: 'b' }, expect: 404 });
  await x('revision: invalid commit on mainline (build skipped)', 'POST', `/api/projects/${P}/variants/${slow.id}/revisions`, {
    json: { intent: '不正コミット', ruleChanges: [], branch: mainline('combat', 'slow'), commit: 'not-hex!' },
    expect: 201,
  });
  const revSlow = (await x('revision: slow mainline (build requested)', 'POST', `/api/projects/${P}/variants/${slow.id}/revisions`, {
    json: { intent: '重く', ruleChanges: [{ key: 'hp', before: '100', after: '150' }], branch: mainline('combat', 'slow'), commit: C.slow },
    expect: 201,
  })).json;
  const buildSlow = revSlow?.build?.build;
  const revTrade = (await x('revision: trade mainline (Cc refuses build)', 'POST', `/api/projects/${P}/variants/${trade.id}/revisions`, {
    json: { intent: '交易所', ruleChanges: [{ key: 'market', after: 'open' }], branch: mainline('economy', 'trade'), commit: C.trade },
    expect: 201,
  })).json;
  const buildTrade = revTrade?.build?.build;
  const revAuto = (await x('revision: auto mainline (build requested)', 'POST', `/api/projects/${P}/variants/${auto.id}/revisions`, {
    json: { intent: '自動採否の版', ruleChanges: [], branch: mainline('combat', 'auto'), commit: C.auto },
    expect: 201,
  })).json;
  const buildAuto = revAuto?.build?.build;

  // ---------------------------------------------------------------- build retry
  const retried = (await x('build retry: failed trade build', 'POST', `/api/projects/${P}/builds/${buildTrade?.id}/retry`, { expect: 201 })).json;
  await x('build retry: not latest attempt -> 422', 'POST', `/api/projects/${P}/builds/${buildTrade?.id}/retry`, { expect: 422 });
  await x('build retry: requested build not retryable -> 422', 'POST', `/api/projects/${P}/builds/${buildFast?.id}/retry`, { expect: 422 });
  await x('build retry: unknown build -> 404', 'POST', `/api/projects/${P}/builds/build_missing/retry`, { expect: 404 });
  await x('build retry: wrong project -> 404', 'POST', `/api/projects/OTHER/builds/${buildFast?.id}/retry`, { expect: 404 });

  // ---------------------------------------------------------------- build hook
  const fastEvent = { dedupeKey: dedupe(fast.id, C.fast), projectCode: P, variantId: fast.id, commit: C.fast };
  await x('hook build-events: no token -> 401', 'POST', '/api/hooks/build-events', { json: { ...fastEvent, seq: 1, state: 'running' }, expect: 401 });
  await x('hook build-events: wrong token -> 401', 'POST', '/api/hooks/build-events', { json: { ...fastEvent, seq: 1, state: 'running' }, headers: { authorization: 'Bearer wrong-token-wrong-token-wrong-token' }, expect: 401 });
  await x('hook build-events: Basic auth -> 401', 'POST', '/api/hooks/build-events', { json: { ...fastEvent, seq: 1, state: 'running' }, headers: { authorization: `Basic ${hookToken}` }, expect: 401 });
  await x('hook build-events: fast running', 'POST', '/api/hooks/build-events', { json: { ...fastEvent, seq: 1, state: 'running', logUri: 'https://ci.example/logs/fast' }, headers: HOOK, expect: 200 });
  const fastDone = (await x('hook build-events: fast succeeded with artifacts', 'POST', '/api/hooks/build-events', {
    json: {
      ...fastEvent,
      seq: 2,
      state: 'succeeded',
      artifacts: [
        { platform: 'web', delivery: 'deployable', uri: 'https://cdn.example/fast/web.zip', sha256: 'ab'.repeat(32), sizeBytes: 123456 },
        { platform: 'win', delivery: 'download', uri: 'https://cdn.example/fast/win.zip' },
      ],
    },
    headers: HOOK,
    expect: 200,
  })).json;
  const [fastWeb, fastWin] = fastDone?.artifacts ?? [];
  await x('hook build-events: duplicate seq (ignored)', 'POST', '/api/hooks/build-events', { json: { ...fastEvent, seq: 2, state: 'succeeded' }, headers: HOOK, expect: 200 });
  await x('hook build-events: after terminal (ignored)', 'POST', '/api/hooks/build-events', { json: { ...fastEvent, seq: 3, state: 'failed' }, headers: HOOK, expect: 200 });
  await x('hook build-events: commit mismatch -> 422', 'POST', '/api/hooks/build-events', { json: { ...fastEvent, commit: 'ffffffffffff', seq: 9, state: 'running' }, headers: HOOK, expect: 422 });
  await x('hook build-events: bad state -> 400', 'POST', '/api/hooks/build-events', { json: { ...fastEvent, seq: 4, state: 'done' }, headers: HOOK, expect: 400 });
  await x('hook build-events: seq not number -> 400', 'POST', '/api/hooks/build-events', { json: { ...fastEvent, seq: '4', state: 'running' }, headers: HOOK, expect: 400 });
  await x('hook build-events: malformed JSON -> 400', 'POST', '/api/hooks/build-events', { raw: '{', headers: HOOK, expect: 400 });
  await x('hook build-events: artifacts not array -> 400', 'POST', '/api/hooks/build-events', { json: { ...fastEvent, seq: 4, state: 'succeeded', artifacts: {} }, headers: HOOK, expect: 400 });
  await x('hook build-events: unknown project -> 404', 'POST', '/api/hooks/build-events', { json: { ...fastEvent, projectCode: 'NOPE', seq: 1, state: 'running' }, headers: HOOK, expect: 404 });
  const slowDone = (await x('hook build-events: slow succeeded', 'POST', '/api/hooks/build-events', {
    json: { dedupeKey: dedupe(slow.id, C.slow), projectCode: P, variantId: slow.id, commit: C.slow, seq: 1, state: 'succeeded', artifacts: [{ platform: 'web', delivery: 'deployable', uri: 'https://cdn.example/slow/web.zip' }] },
    headers: HOOK,
    expect: 200,
  })).json;
  await x('hook build-events: failed event for refused retry (ignored, terminal)', 'POST', '/api/hooks/build-events', {
    json: { dedupeKey: retried?.dedupeKey, projectCode: P, variantId: trade.id, commit: C.trade, seq: 1, state: 'failed', failureSummary: 'link error', logUri: 'https://ci.example/logs/trade' },
    headers: HOOK,
    expect: 200,
  });
  await x('hook build-events: Cc-originated build (hook-reported)', 'POST', '/api/hooks/build-events', {
    json: { dedupeKey: 'cc-own-build-1', projectCode: P, variantId: slow.id, commit: C.orphan, seq: 1, state: 'running' },
    headers: HOOK,
    expect: 200,
  });
  await x('hook build-events: invalid artifact uri -> 422', 'POST', '/api/hooks/build-events', {
    json: { dedupeKey: 'cc-own-build-1', projectCode: P, variantId: slow.id, commit: C.orphan, seq: 2, state: 'succeeded', artifacts: [{ platform: 'web', delivery: 'deployable', uri: 'ftp://x' }] },
    headers: HOOK,
    expect: 422,
  });
  const autoDone = (await x('hook build-events: auto succeeded', 'POST', '/api/hooks/build-events', {
    json: { dedupeKey: dedupe(auto.id, C.auto), projectCode: P, variantId: auto.id, commit: C.auto, seq: 1, state: 'succeeded', artifacts: [{ platform: 'web', delivery: 'deployable', uri: 'https://cdn.example/auto/web.zip' }] },
    headers: HOOK,
    expect: 200,
  })).json;
  const fastBuildId = fastDone?.build?.id ?? buildFast?.id;
  const slowBuildId = slowDone?.build?.id ?? buildSlow?.id;
  const autoBuildId = autoDone?.build?.id ?? buildAuto?.id;
  const latestTradeBuildId = retried?.id;

  // ---------------------------------------------------------------- comments
  const c1 = (await x('comment: human on fast with played build', 'POST', `/api/projects/${P}/variants/${fast.id}/comments`, {
    json: { author: 'mika', body: '楽しい', playedBuildId: fastBuildId, revisionId: revFast?.revision?.id },
    expect: 201,
  })).json;
  const c2 = (await x('comment: reply', 'POST', `/api/projects/${P}/variants/${fast.id}/comments`, { json: { author: 'neco', body: '  どの辺が?  ', parentId: c1?.id }, expect: 201 })).json;
  await x('comment: reply to reply', 'POST', `/api/projects/${P}/variants/${fast.id}/comments`, { json: { authorKind: 'human', author: 'mika', body: '序盤のテンポ', parentId: c2?.id }, expect: 201 });
  const c3 = (await x('comment: human on slow', 'POST', `/api/projects/${P}/variants/${slow.id}/comments`, { json: { author: 'taro', body: '重すぎる' }, expect: 201 })).json;
  await x('comment: AI summary', 'POST', `/api/projects/${P}/variants/${fast.id}/comments`, {
    json: { authorKind: 'ai-summary', agent: 'summarizer', sourceCommentIds: [c1?.id, c3?.id], body: 'テンポ評価は好意的' },
    expect: 201,
  });
  await x('comment: AI summary without sources -> 422', 'POST', `/api/projects/${P}/variants/${fast.id}/comments`, { json: { authorKind: 'ai-summary', agent: 'a', body: 'x' }, expect: 422 });
  await x('comment: AI summary with unknown source -> 422', 'POST', `/api/projects/${P}/variants/${fast.id}/comments`, { json: { authorKind: 'ai-summary', agent: 'a', body: 'x', sourceCommentIds: ['comment_missing'] }, expect: 422 });
  await x('comment: empty body -> 422', 'POST', `/api/projects/${P}/variants/${fast.id}/comments`, { json: { author: 'a', body: '   ' }, expect: 422 });
  await x('comment: too long -> 422', 'POST', `/api/projects/${P}/variants/${fast.id}/comments`, { json: { author: 'a', body: 'あ'.repeat(4001) }, expect: 422 });
  await x('comment: blank author -> 422', 'POST', `/api/projects/${P}/variants/${fast.id}/comments`, { json: { author: ' ', body: 'x' }, expect: 422 });
  await x('comment: parent on other variant -> 422', 'POST', `/api/projects/${P}/variants/${slow.id}/comments`, { json: { author: 'a', body: 'x', parentId: c1?.id }, expect: 422 });
  await x('comment: build of other variant -> 422', 'POST', `/api/projects/${P}/variants/${slow.id}/comments`, { json: { author: 'a', body: 'x', playedBuildId: fastBuildId }, expect: 422 });
  await x('comment: unknown build -> 404', 'POST', `/api/projects/${P}/variants/${fast.id}/comments`, { json: { author: 'a', body: 'x', playedBuildId: 'build_missing' }, expect: 404 });
  await x('comment: bad authorKind -> 400', 'POST', `/api/projects/${P}/variants/${fast.id}/comments`, { json: { authorKind: 'robot', body: 'x' }, expect: 400 });
  await x('comment: missing author -> 400', 'POST', `/api/projects/${P}/variants/${fast.id}/comments`, { json: { body: 'x' }, expect: 400 });
  await x('comment: wrong project -> 404', 'POST', `/api/projects/OTHER/variants/${fast.id}/comments`, { json: { author: 'a', body: 'x' }, expect: 404 });
  await x('comment: unknown project -> 404', 'POST', `/api/projects/NOPE/variants/${fast.id}/comments`, { json: { author: 'a', body: 'x' }, expect: 404 });

  // ---------------------------------------------------------------- ratings
  await x('rating: fast fun=4', 'POST', `/api/projects/${P}/variants/${fast.id}/ratings`, { json: { playedBuildId: fastBuildId, rater: 'mika', scores: { fun: 4 } }, expect: 201 });
  await x('rating: fast fun=5', 'POST', `/api/projects/${P}/variants/${fast.id}/ratings`, { json: { playedBuildId: fastBuildId, rater: ' neco ', scores: { fun: 5 } }, expect: 201 });
  await x('rating: slow fun=2', 'POST', `/api/projects/${P}/variants/${slow.id}/ratings`, { json: { playedBuildId: slowBuildId, rater: 'taro', scores: { fun: 2 } }, expect: 201 });
  await x('rating: auto fun=5', 'POST', `/api/projects/${P}/variants/${auto.id}/ratings`, { json: { playedBuildId: autoBuildId, rater: 'mika', scores: { fun: 5 } }, expect: 201 });
  await x('rating: out of range -> 422', 'POST', `/api/projects/${P}/variants/${fast.id}/ratings`, { json: { playedBuildId: fastBuildId, rater: 'x', scores: { fun: 9 } }, expect: 422 });
  await x('rating: non-integer -> 422', 'POST', `/api/projects/${P}/variants/${fast.id}/ratings`, { json: { playedBuildId: fastBuildId, rater: 'x', scores: { fun: 2.5 } }, expect: 422 });
  await x('rating: unknown axis -> 422', 'POST', `/api/projects/${P}/variants/${fast.id}/ratings`, { json: { playedBuildId: fastBuildId, rater: 'x', scores: { fun: 3, art: 3 } }, expect: 422 });
  await x('rating: blank rater -> 422', 'POST', `/api/projects/${P}/variants/${fast.id}/ratings`, { json: { playedBuildId: fastBuildId, rater: ' ', scores: { fun: 3 } }, expect: 422 });
  await x('rating: build of other variant -> 422', 'POST', `/api/projects/${P}/variants/${fast.id}/ratings`, { json: { playedBuildId: slowBuildId, rater: 'x', scores: { fun: 3 } }, expect: 422 });
  await x('rating: score not number -> 400', 'POST', `/api/projects/${P}/variants/${fast.id}/ratings`, { json: { playedBuildId: fastBuildId, rater: 'x', scores: { fun: '3' } }, expect: 400 });
  await x('rating: missing playedBuildId -> 400', 'POST', `/api/projects/${P}/variants/${fast.id}/ratings`, { json: { rater: 'x', scores: { fun: 3 } }, expect: 400 });

  // ---------------------------------------------------------------- debug feedback
  const claim = { projectCode: P, variantId: fast.id, buildId: fastBuildId, commit: C.fast };
  await x('debug feedback: comment + rating', 'POST', '/api/debug/feedback', { json: { ...claim, player: 'tester', body: 'ボス戦が楽しい', scores: { fun: 3 } }, expect: 201 });
  await x('debug feedback: rating only', 'POST', '/api/debug/feedback', { json: { ...claim, player: 'tester2', scores: { fun: 3 } }, expect: 201 });
  await x('debug feedback: comment only', 'POST', '/api/debug/feedback', { json: { ...claim, player: 'tester3', body: '短い' }, expect: 201 });
  await x('debug feedback: empty post -> 422', 'POST', '/api/debug/feedback', { json: { ...claim, player: 'tester', body: '  ' }, expect: 422 });
  await x('debug feedback: commit mismatch -> 422', 'POST', '/api/debug/feedback', { json: { ...claim, commit: 'ffffffffffff', player: 'tester', body: 'x' }, expect: 422 });
  await x('debug feedback: bad score -> 422', 'POST', '/api/debug/feedback', { json: { ...claim, player: 'tester', scores: { fun: 0 } }, expect: 422 });
  await x('debug feedback: Cf Flow disabled -> 403', 'POST', '/api/debug/feedback', { json: { ...claim, projectCode: 'NOFLOW', player: 'tester', body: 'x' }, expect: 403 });
  await x('debug feedback: unknown variant -> 404', 'POST', '/api/debug/feedback', { json: { ...claim, variantId: 'variant_missing', player: 'tester', body: 'x' }, expect: 404 });
  await x('debug feedback: unknown project -> 404', 'POST', '/api/debug/feedback', { json: { ...claim, projectCode: 'NOPE', player: 'tester', body: 'x' }, expect: 404 });
  await x('debug feedback: missing commit -> 400', 'POST', '/api/debug/feedback', { json: { projectCode: P, variantId: fast.id, buildId: fastBuildId, player: 'tester', body: 'x' }, expect: 400 });

  // ---------------------------------------------------------------- work requests (spawn) + reconcile
  const reqBase = { variantId: fast.id, destinationId: 'studio', title: 'HP 調整', brief: '序盤の HP を見直す', sourceCommentIds: [c1?.id, c2?.id], requestedBy: 'neco' };
  await x('request: spawn tune-hp (spawned + harness select)', 'POST', `/api/projects/${P}/requests`, { json: { ...reqBase, task: 'tune-hp' }, expect: 201 });
  await x('request: same identity (existing)', 'POST', `/api/projects/${P}/requests`, { json: { ...reqBase, task: 'tune-hp', title: '別題名' }, expect: 201 });
  const flaky = (await x('request: flaky spawn (unknown)', 'POST', `/api/projects/${P}/requests`, { json: { ...reqBase, task: 'flaky-one', destinationId: 'discord' }, expect: 201 })).json;
  const ghost = (await x('request: ghost spawn (unknown, Cc did start)', 'POST', `/api/projects/${P}/requests`, { json: { ...reqBase, task: 'ghost-one' }, expect: 201 })).json;
  const rejected = (await x('request: Cc refuses spawn (rejected)', 'POST', `/api/projects/${P}/requests`, { json: { ...reqBase, task: 'refused', title: '[reject] 不可' }, expect: 201 })).json;
  await x('request: unknown destination -> 422', 'POST', `/api/projects/${P}/requests`, { json: { ...reqBase, task: 'x', destinationId: 'nowhere' }, expect: 422 });
  await x('request: invalid task slug -> 422', 'POST', `/api/projects/${P}/requests`, { json: { ...reqBase, task: 'Bad Task' }, expect: 422 });
  await x('request: blank title -> 422', 'POST', `/api/projects/${P}/requests`, { json: { ...reqBase, task: 'blank', title: ' ' }, expect: 422 });
  await x('request: unknown source comment -> 422', 'POST', `/api/projects/${P}/requests`, { json: { ...reqBase, task: 'src', sourceCommentIds: ['comment_missing'] }, expect: 422 });
  await x('request: missing task -> 400', 'POST', `/api/projects/${P}/requests`, { json: { ...reqBase, task: undefined }, expect: 400 });
  await x('request: wrong project -> 404', 'POST', '/api/projects/OTHER/requests', { json: { ...reqBase, task: 'x' }, expect: 404 });
  await x('reconcile: flaky without resend (lookup absent)', 'POST', `/api/projects/${P}/requests/${flaky?.id}/reconcile`, { json: {}, expect: 200 });
  await x('reconcile: flaky not_sent, no resend flag (unchanged)', 'POST', `/api/projects/${P}/requests/${flaky?.id}/reconcile`, { json: { resendIfAbsent: false }, expect: 200 });
  await x('reconcile: flaky resend', 'POST', `/api/projects/${P}/requests/${flaky?.id}/reconcile`, { json: { resendIfAbsent: true }, expect: 200 });
  await x('reconcile: ghost (lookup found)', 'POST', `/api/projects/${P}/requests/${ghost?.id}/reconcile`, { json: { resendIfAbsent: true }, expect: 200 });
  await x('reconcile: rejected (nothing to do)', 'POST', `/api/projects/${P}/requests/${rejected?.id}/reconcile`, { expect: 200 });
  await x('reconcile: unknown request -> 404', 'POST', `/api/projects/${P}/requests/request_missing/reconcile`, { json: {}, expect: 404 });
  await x('reconcile: malformed JSON -> 400', 'POST', `/api/projects/${P}/requests/${ghost?.id}/reconcile`, { raw: 'nope', expect: 400 });

  // ---------------------------------------------------------------- selections (harness)
  await x('selection: register Cc session', 'POST', `/api/projects/${P}/selections`, { json: { variantId: slow.id, task: 'manual-work', sessionId: 'cc-human-1' }, expect: 201 });
  await x('selection: Cc rejects session', 'POST', `/api/projects/${P}/selections`, { json: { variantId: slow.id, task: 'manual-work', sessionId: 'reject-1' }, expect: 201 });
  await x('selection: blank session -> 422', 'POST', `/api/projects/${P}/selections`, { json: { variantId: slow.id, task: 'manual-work', sessionId: ' ' }, expect: 422 });
  await x('selection: invalid task -> 422', 'POST', `/api/projects/${P}/selections`, { json: { variantId: slow.id, task: 'main', sessionId: 's' }, expect: 422 });
  await x('selection: unknown variant -> 404', 'POST', `/api/projects/${P}/selections`, { json: { variantId: 'variant_missing', task: 't', sessionId: 's' }, expect: 404 });
  await x('selection: missing sessionId -> 400', 'POST', `/api/projects/${P}/selections`, { json: { variantId: slow.id, task: 't' }, expect: 400 });

  // ---------------------------------------------------------------- playtest results hook
  const playtest = { id: 'pt-fast-1', projectCode: P, variantId: fast.id, buildId: fastBuildId, commit: C.fast, origin: 'human', summary: ' 通しで遊べた ', observedAt: '2026-01-02T03:04:05Z', outcome: 'passed', criticalBug: false };
  await x('hook playtest: no token -> 401', 'POST', '/api/hooks/playtest-results', { json: playtest, expect: 401 });
  await x('hook playtest: record', 'POST', '/api/hooks/playtest-results', { json: playtest, headers: HOOK, expect: 200 });
  await x('hook playtest: replay (same)', 'POST', '/api/hooks/playtest-results', { json: playtest, headers: HOOK, expect: 200 });
  await x('hook playtest: same id, other content -> 409', 'POST', '/api/hooks/playtest-results', { json: { ...playtest, summary: '別内容' }, headers: HOOK, expect: 409 });
  await x('hook playtest: without outcome', 'POST', '/api/hooks/playtest-results', { json: { ...playtest, id: 'pt-fast-2', outcome: undefined, criticalBug: undefined, origin: 'ai', observedAt: '2026-01-02T03:04:06.250Z' }, headers: HOOK, expect: 200 });
  await x('hook playtest: auto passed', 'POST', '/api/hooks/playtest-results', { json: { ...playtest, id: 'pt-auto-1', variantId: auto.id, buildId: autoBuildId, commit: C.auto, origin: 'system' }, headers: HOOK, expect: 200 });
  await x('hook playtest: build mismatch -> 422', 'POST', '/api/hooks/playtest-results', { json: { ...playtest, id: 'pt-x', buildId: slowBuildId }, headers: HOOK, expect: 422 });
  await x('hook playtest: bad timestamp -> 422', 'POST', '/api/hooks/playtest-results', { json: { ...playtest, id: 'pt-y', observedAt: '2026-01-02 03:04:05' }, headers: HOOK, expect: 422 });
  await x('hook playtest: bad id -> 422', 'POST', '/api/hooks/playtest-results', { json: { ...playtest, id: '-bad id' }, headers: HOOK, expect: 422 });
  await x('hook playtest: bad origin -> 400', 'POST', '/api/hooks/playtest-results', { json: { ...playtest, origin: 'robot' }, headers: HOOK, expect: 400 });
  await x('hook playtest: outcome without criticalBug -> 400', 'POST', '/api/hooks/playtest-results', { json: { ...playtest, criticalBug: undefined }, headers: HOOK, expect: 400 });

  // ---------------------------------------------------------------- decisions + integration hook
  const adopted = (await x('decision: adopt fast', 'POST', `/api/projects/${P}/decisions`, {
    json: { variantId: fast.id, verdict: 'adopted', commit: C.fast, reason: '評価が高い', decidedBy: 'neco', relatedCommentIds: [c1?.id], ratingDigest: 'fun 4.0 (3)' },
    expect: 201,
  })).json;
  const declined = (await x('decision: decline slow', 'POST', `/api/projects/${P}/decisions`, { json: { variantId: slow.id, verdict: 'declined', reason: '重すぎる', decidedBy: 'neco' }, expect: 201 })).json;
  await x('decision: adopt trade without artifact -> 422', 'POST', `/api/projects/${P}/decisions`, { json: { variantId: trade.id, verdict: 'adopted', commit: C.trade, reason: 'x', decidedBy: 'neco' }, expect: 422 });
  await x('decision: adopt without commit -> 422', 'POST', `/api/projects/${P}/decisions`, { json: { variantId: fast.id, verdict: 'adopted', reason: 'x', decidedBy: 'neco' }, expect: 422 });
  await x('decision: blank reason -> 422', 'POST', `/api/projects/${P}/decisions`, { json: { variantId: fast.id, verdict: 'declined', reason: ' ', decidedBy: 'neco' }, expect: 422 });
  await x('decision: bad verdict -> 400', 'POST', `/api/projects/${P}/decisions`, { json: { variantId: fast.id, verdict: 'held', reason: 'x', decidedBy: 'neco' }, expect: 400 });
  await x('decision: unknown variant -> 404', 'POST', `/api/projects/${P}/decisions`, { json: { variantId: 'variant_missing', verdict: 'declined', reason: 'x', decidedBy: 'neco' }, expect: 404 });
  const integration = { projectCode: P, decisionId: adopted?.id, source: 'github', commit: C.fast, outcome: 'integrated', ref: 'refs/pull/42/merge' };
  await x('hook integration: no token -> 401', 'POST', '/api/hooks/integration', { json: integration, expect: 401 });
  await x('hook integration: failed first', 'POST', '/api/hooks/integration', { json: { ...integration, source: 'revisor', outcome: 'failed', detail: 'conflict' }, headers: HOOK, expect: 200 });
  await x('hook integration: integrated', 'POST', '/api/hooks/integration', { json: integration, headers: HOOK, expect: 200 });
  await x('hook integration: repeated (no change)', 'POST', '/api/hooks/integration', { json: { ...integration, ref: 'other' }, headers: HOOK, expect: 200 });
  await x('hook integration: declined decision -> 422', 'POST', '/api/hooks/integration', { json: { ...integration, decisionId: declined?.id }, headers: HOOK, expect: 422 });
  await x('hook integration: commit mismatch -> 422', 'POST', '/api/hooks/integration', { json: { ...integration, commit: 'ffffffffffff' }, headers: HOOK, expect: 422 });
  await x('hook integration: unknown decision -> 404', 'POST', '/api/hooks/integration', { json: { ...integration, decisionId: 'decision_missing' }, headers: HOOK, expect: 404 });
  await x('hook integration: bad source -> 400', 'POST', '/api/hooks/integration', { json: { ...integration, source: 'gitlab' }, headers: HOOK, expect: 400 });
  await x('hook integration: bad outcome -> 400', 'POST', '/api/hooks/integration', { json: { ...integration, outcome: 'merged' }, headers: HOOK, expect: 400 });

  // ---------------------------------------------------------------- deployments (identity via Cc)
  const deploy = { artifactId: fastWeb?.id, environment: '試遊', confirmArtifactId: fastWeb?.id, confirmEnvironment: '試遊' };
  await x('deploy: manager (recorded, target not connected)', 'POST', `/api/projects/${P}/deployments`, { json: deploy, headers: { authorization: 'Bearer manager-token' }, expect: 201 });
  await x('deploy: member -> 403', 'POST', `/api/projects/${P}/deployments`, { json: deploy, headers: { authorization: 'Bearer member-token' }, expect: 403 });
  await x('deploy: unknown token -> 401', 'POST', `/api/projects/${P}/deployments`, { json: deploy, headers: { authorization: 'Bearer stranger' }, expect: 401 });
  await x('deploy: no token -> 401', 'POST', `/api/projects/${P}/deployments`, { json: deploy, expect: 401 });
  await x('deploy: download-only artifact -> 422', 'POST', `/api/projects/${P}/deployments`, { json: { ...deploy, artifactId: fastWin?.id, confirmArtifactId: fastWin?.id }, headers: { authorization: 'Bearer manager-token' }, expect: 422 });
  await x('deploy: confirmation mismatch -> 422', 'POST', `/api/projects/${P}/deployments`, { json: { ...deploy, confirmEnvironment: 'staging' }, headers: { authorization: 'Bearer manager-token' }, expect: 422 });
  await x('deploy: unknown environment -> 422', 'POST', `/api/projects/${P}/deployments`, { json: { ...deploy, environment: 'prod', confirmEnvironment: 'prod' }, headers: { authorization: 'Bearer manager-token' }, expect: 422 });
  await x('deploy: unknown artifact -> 404', 'POST', `/api/projects/${P}/deployments`, { json: { ...deploy, artifactId: 'artifact_missing', confirmArtifactId: 'artifact_missing' }, headers: { authorization: 'Bearer manager-token' }, expect: 404 });
  await x('deploy: role mapping undecided (OTHER) -> 403', 'POST', '/api/projects/OTHER/deployments', { json: deploy, headers: { authorization: 'Bearer manager-token' }, expect: 403 });
  await x('deploy: missing field -> 400', 'POST', `/api/projects/${P}/deployments`, { json: { artifactId: 'a' }, headers: { authorization: 'Bearer manager-token' }, expect: 400 });

  // ---------------------------------------------------------------- autonomous adoption, proposals
  await x('autonomous status: no token -> 401', 'GET', `/api/projects/${P}/autonomous-adoption`, { expect: 401 });
  await x('autonomous status: default policy', 'GET', `/api/projects/${P}/autonomous-adoption`, { headers: HOOK, expect: 200 });
  await x('autonomous status: unknown project -> 404', 'GET', '/api/projects/NOPE/autonomous-adoption', { headers: HOOK, expect: 404 });
  await x('auto-evaluate: no token -> 401', 'POST', `/api/projects/${P}/variants/${auto.id}/auto-evaluate`, { expect: 401 });
  await x('auto-evaluate: policy disabled', 'POST', `/api/projects/${P}/variants/${auto.id}/auto-evaluate`, { headers: HOOK, expect: 200 });
  await x('policy: no token -> 401', 'PUT', `/api/projects/${P}/autonomous-adoption/policy`, { json: { enabled: true }, expect: 401 });
  await x('policy: unknown key -> 422', 'PUT', `/api/projects/${P}/autonomous-adoption/policy`, { json: { enabled: true, surprise: 1 }, headers: HOOK, expect: 422 });
  await x('policy: ratio out of range -> 422', 'PUT', `/api/projects/${P}/autonomous-adoption/policy`, { json: { minRatingScore: 2 }, headers: HOOK, expect: 422 });
  await x('policy: unknown project -> 404', 'PUT', '/api/projects/NOPE/autonomous-adoption/policy', { json: { enabled: true }, headers: HOOK, expect: 404 });
  await x('policy: malformed JSON -> 400', 'PUT', `/api/projects/${P}/autonomous-adoption/policy`, { raw: '{', headers: HOOK, expect: 400 });
  await x('policy: enable', 'PUT', `/api/projects/${P}/autonomous-adoption/policy`, {
    json: { enabled: true, maxActiveVariants: 10, minPlaytests: 1, minRatings: 1, minRatingScore: 0.5, maxCriticalBugs: 0, maxFailureRate: 0.25 },
    headers: HOOK,
    expect: 200,
  });
  await x('auto-evaluate: auto adopted', 'POST', `/api/projects/${P}/variants/${auto.id}/auto-evaluate`, { headers: HOOK, expect: 200 });
  await x('auto-evaluate: auto again (automatic, unchanged)', 'POST', `/api/projects/${P}/variants/${auto.id}/auto-evaluate`, { headers: HOOK, expect: 200 });
  await x('auto-evaluate: fast (manual decision wins)', 'POST', `/api/projects/${P}/variants/${fast.id}/auto-evaluate`, { headers: HOOK, expect: 200 });
  await x('auto-evaluate: trade (held, build failed)', 'POST', `/api/projects/${P}/variants/${trade.id}/auto-evaluate`, { headers: HOOK, expect: 200 });
  await x('auto-evaluate: trade again (held replay)', 'POST', `/api/projects/${P}/variants/${trade.id}/auto-evaluate`, { headers: HOOK, expect: 200 });
  await x('auto-evaluate: unknown variant -> 404', 'POST', `/api/projects/${P}/variants/variant_missing/auto-evaluate`, { headers: HOOK, expect: 404 });

  const proposal = { proposalId: 'prop-1', projectCode: P, title: '回避アクション', summary: '回避を足す', origin: 'ai', evidence: ['comment:1', 'https://example.test/clip'], targetTide: 'combat' };
  await x('hook proposals: no token -> 401', 'POST', '/api/hooks/proposals', { json: proposal, expect: 401 });
  await x('hook proposals: create in combat', 'POST', '/api/hooks/proposals', { json: proposal, headers: HOOK, expect: 201 });
  await x('hook proposals: replay (existing)', 'POST', '/api/hooks/proposals', { json: proposal, headers: HOOK, expect: 200 });
  const propNew = (await x('hook proposals: new default tide', 'POST', '/api/hooks/proposals', { json: { ...proposal, proposalId: 'prop-2', targetTide: undefined, origin: 'human', evidence: [] }, headers: HOOK, expect: 201 })).json;
  await x('hook proposals: invalid tide slug -> 422', 'POST', '/api/hooks/proposals', { json: { ...proposal, proposalId: 'prop-3', targetTide: 'Bad Tide' }, headers: HOOK, expect: 422 });
  await x('hook proposals: bad origin -> 400', 'POST', '/api/hooks/proposals', { json: { ...proposal, proposalId: 'prop-4', origin: 'robot' }, headers: HOOK, expect: 400 });
  await x('hook proposals: evidence not array -> 400', 'POST', '/api/hooks/proposals', { json: { ...proposal, proposalId: 'prop-5', evidence: 'x' }, headers: HOOK, expect: 400 });
  await x('auto-evaluate: proposal variant (held, no target)', 'POST', `/api/projects/${P}/variants/${propNew?.variant?.id}/auto-evaluate`, { headers: HOOK, expect: 200 });
  await x('autonomous status: after evaluations', 'GET', `/api/projects/${P}/autonomous-adoption`, { headers: HOOK, expect: 200 });

  // ---------------------------------------------------------------- tide closure
  const closeBody = { reason: '見込みなし', origin: 'human', closedBy: 'neco' };
  await x('close tide: no token -> 401', 'POST', `/api/projects/${P}/tides/dead-end/close`, { json: closeBody, expect: 401 });
  await x('close tide: dead-end', 'POST', `/api/projects/${P}/tides/dead-end/close`, { json: closeBody, headers: HOOK, expect: 200 });
  await x('close tide: again (alreadyClosed)', 'POST', `/api/projects/${P}/tides/dead-end/close`, { json: { ...closeBody, reason: '二度目' }, headers: HOOK, expect: 200 });
  await x('close tide: economy by ai', 'POST', `/api/projects/${P}/tides/economy/close`, { json: { ...closeBody, origin: 'ai', closedBy: 'evaluator' }, headers: HOOK, expect: 200 });
  await x('close tide: invalid slug -> 400', 'POST', `/api/projects/${P}/tides/Bad_Slug/close`, { json: closeBody, headers: HOOK, expect: 400 });
  await x('close tide: unknown tide -> 404', 'POST', `/api/projects/${P}/tides/nothing/close`, { json: closeBody, headers: HOOK, expect: 404 });
  await x('close tide: blank reason -> 400/422', 'POST', `/api/projects/${P}/tides/combat/close`, { json: { ...closeBody, reason: ' ' }, headers: HOOK, expect: 400 });
  await x('close tide: bad origin -> 400', 'POST', `/api/projects/${P}/tides/combat/close`, { json: { ...closeBody, origin: 'robot' }, headers: HOOK, expect: 400 });
  await x('close tide: unknown project -> 404', 'POST', '/api/projects/NOPE/tides/combat/close', { json: closeBody, headers: HOOK, expect: 404 });
  await x('hook proposals: closed tide -> 409', 'POST', '/api/hooks/proposals', { json: { ...proposal, proposalId: 'prop-6', targetTide: 'economy' }, headers: HOOK, expect: 409 });
  await x('policy: capacity 1', 'PUT', `/api/projects/${P}/autonomous-adoption/policy`, { json: { enabled: true, maxActiveVariants: 1 }, headers: HOOK, expect: 200 });
  await x('hook proposals: capacity reached -> 409', 'POST', '/api/hooks/proposals', { json: { ...proposal, proposalId: 'prop-7' }, headers: HOOK, expect: 409 });
  await x('tides: list after closures', 'GET', `/api/projects/${P}/tides`, { expect: 200 });

  // ---------------------------------------------------------------- top-rated, overview
  await x('top-rated: default', 'GET', `/api/projects/${P}/variants/top-rated`, { expect: 200 });
  await x('top-rated: limit=2 min_score=0', 'GET', `/api/projects/${P}/variants/top-rated?limit=2&min_score=0`, { expect: 200 });
  await x('top-rated: min_score=0 (all)', 'GET', `/api/projects/${P}/variants/top-rated?min_score=0`, { expect: 200 });
  await x('top-rated: limit=0 -> 400', 'GET', `/api/projects/${P}/variants/top-rated?limit=0`, { expect: 400 });
  await x('top-rated: min_score=abc -> 400', 'GET', `/api/projects/${P}/variants/top-rated?min_score=abc`, { expect: 400 });
  await x('top-rated: unknown project -> 404', 'GET', '/api/projects/NOPE/variants/top-rated', { expect: 404 });
  await x('overview: project', 'GET', `/api/projects/${P}/overview`, { expect: 200 });
  await x('overview: selected fast', 'GET', `/api/projects/${P}/overview?variant=${fast.id}`, { expect: 200 });
  await x('overview: selected trade', 'GET', `/api/projects/${P}/overview?variant=${trade.id}`, { expect: 200 });
  await x('overview: unknown variant', 'GET', `/api/projects/${P}/overview?variant=variant_missing`, { expect: 200 });
  await x('overview: unknown project -> 404', 'GET', '/api/projects/NOPE/overview', { expect: 404 });

  // ---------------------------------------------------------------- Web UI (optional: --with-ui)
  // The Web UI is not part of the C++ port, so HTML pages and form posts only run on request.
  if (withUi) {
  // HTML pages and view states
  await x('ui: page: index', 'GET', '/', { expect: 200 });
  await x('ui: page: project', 'GET', `/projects/${P}`, { expect: 200 });
  for (const tab of ['concept', 'rules', 'talk', 'results', 'work', 'decision']) {
    await x(`ui: page: fast detail tab=${tab}`, 'GET', `/projects/${P}?variant=${fast.id}&view=detail&tab=${tab}`, { expect: 200 });
  }
  await x('ui: page: compare fast vs slow, rules, zoom 1.5', 'GET', `/projects/${P}?variant=${fast.id}&compare=${slow.id}&tab=rules&zoom=1.5`, { expect: 200 });
  await x('ui: page: trade results, zoom fit', 'GET', `/projects/${P}?variant=${trade.id}&tab=results&zoom=fit`, { expect: 200 });
  await x('ui: page: auto decision, zoom 0.5', 'GET', `/projects/${P}?variant=${auto.id}&tab=decision&view=detail&zoom=0.5`, { expect: 200 });
  await x('ui: page: slow work', 'GET', `/projects/${P}?variant=${slow.id}&tab=work&view=graph&zoom=2`, { expect: 200 });
  await x('ui: page: proposal variant', 'GET', `/projects/${P}?variant=${propNew?.variant?.id}`, { expect: 200 });
  await x('ui: page: bogus view state values', 'GET', `/projects/${P}?variant=&tab=nope&view=weird&zoom=3&compare=${slow.id}`, { expect: 200 });
  await x('ui: page: unknown variant', 'GET', `/projects/${P}?variant=variant_missing&view=detail`, { expect: 200 });
  await x('ui: page: error banner', 'GET', `/projects/${P}?error=${encodeURIComponent('<b>失敗</b> & "引用"')}`, { expect: 200 });
  await x('ui: page: project OTHER (empty)', 'GET', '/projects/OTHER', { expect: 200 });
  await x('ui: page: project NOFIELD', 'GET', '/projects/NOFIELD', { expect: 200 });
  await x('ui: page: unknown project -> 404', 'GET', '/projects/NOPE', { expect: 404 });
  await x('ui: page: top-rated', 'GET', `/projects/${P}/top-rated`, { expect: 200 });
  await x('ui: page: top-rated min_score=0', 'GET', `/projects/${P}/top-rated?min_score=0&limit=5`, { expect: 200 });
  await x('ui: page: top-rated bad limit -> 400', 'GET', `/projects/${P}/top-rated?limit=abc`, { expect: 400 });
  await x('ui: page: top-rated unknown project -> 404', 'GET', '/projects/NOPE/top-rated', { expect: 404 });

  // form posts (PRG)
  const F = `/projects/${P}`;
  await follow('ui: form refresh', await x('ui: form: flow refresh', 'POST', `${F}/flow-status/refresh`, { form: {}, expect: 303 }));
  await x('ui: form: flow refresh unknown project', 'POST', '/projects/NOPE/flow-status/refresh', { form: {}, expect: 303 });
  await x('ui: form: create tide', 'POST', `${F}/tides`, { form: { slug: 'form-tide', title: 'フォーム潮流', concept: 'フォームから' }, expect: 303 });
  await follow('ui: form tide error', await x('ui: form: duplicate tide (error redirect)', 'POST', `${F}/tides`, { form: { slug: 'form-tide', title: 'x', concept: 'x' }, expect: 303 }));
  const formVariant = await x('ui: form: create variant', 'POST', `${F}/variants`, {
    form: { tideId: combat.id, slug: 'form-variant', title: 'フォーム亜流', concept: 'フォームから作成', rules: 'hp: 80\nspeed : 7\n\nflag', branchedFromVariantId: fast.id, branchedFromCommit: C.fast },
    expect: 303,
  });
  const formVariantId = variantFromLocation(formVariant.location);
  await follow('ui: form variant', formVariant);
  await x('ui: form: create variant error (unknown tide)', 'POST', `${F}/variants`, { form: { tideId: 'tide_missing', slug: 'x', title: 'x', concept: 'x' }, expect: 303 });
  await follow('ui: form revision', await x('ui: form: revision on form variant mainline', 'POST', `${F}/variants/${formVariantId}/revisions`, {
    form: { intent: 'フォーム改修', summary: '要約', ruleChanges: 'hp | 80 | 90\nshield |  | on\n', branch: mainline('combat', 'form-variant'), commit: ` ${C.form} ` },
    expect: 303,
  }));
  await x('ui: form: revision error (conflict)', 'POST', `${F}/variants/${formVariantId}/revisions`, { form: { intent: 'x', ruleChanges: 'hp | 1 | 2', branch: 'b' }, expect: 303 });
  await follow('ui: form comment', await x('ui: form: comment', 'POST', `${F}/variants/${fast.id}/comments`, { form: { author: 'form-user', body: 'フォームからのコメント', parentId: ` ${c1?.id} `, playedBuildId: fastBuildId }, expect: 303 }));
  await x('ui: form: comment error (empty)', 'POST', `${F}/variants/${fast.id}/comments`, { form: { author: 'form-user', body: '' }, expect: 303 });
  await follow('ui: form rating', await x('ui: form: rating', 'POST', `${F}/variants/${fast.id}/ratings`, { form: { playedBuildId: fastBuildId, rater: 'form-user', 'score.fun': '2' }, expect: 303 }));
  await x('ui: form: rating error (bad score)', 'POST', `${F}/variants/${fast.id}/ratings`, { form: { playedBuildId: fastBuildId, rater: 'form-user', 'score.fun': 'abc' }, expect: 303 });
  await follow('ui: form request', await x('ui: form: work request', 'POST', `${F}/requests`, {
    form: { variantId: fast.id, destinationId: 'discord', title: 'フォーム依頼', brief: 'フォームから依頼', task: 'form-task', sourceCommentIds: ` ${c1?.id}, ${c2?.id} ,`, requestedBy: 'form-user' },
    expect: 303,
  }));
  const ghostForm = (await x('ui: request: ghost for form reconcile', 'POST', `/api/projects/${P}/requests`, { json: { ...reqBase, task: 'ghost-form' }, expect: 201 })).json;
  await x('ui: form: work request error (no destination)', 'POST', `${F}/requests`, { form: { variantId: fast.id, destinationId: '', title: 'x', brief: 'x', task: 'x', requestedBy: 'x' }, expect: 303 });
  await follow('ui: form reconcile', await x('ui: form: reconcile', 'POST', `${F}/requests/${ghostForm?.id}/reconcile`, { form: { resendIfAbsent: '1' }, expect: 303 }));
  await x('ui: form: reconcile unknown', 'POST', `${F}/requests/request_missing/reconcile`, { form: {}, expect: 303 });
  await follow('ui: form retry', await x('ui: form: build retry (latest failed trade attempt)', 'POST', `${F}/builds/${latestTradeBuildId}/retry`, { form: {}, expect: 303 }));
  await x('ui: form: build retry error', 'POST', `${F}/builds/build_missing/retry`, { form: {}, expect: 303 });
  await follow('ui: form deploy', await x('ui: form: deploy (manager)', 'POST', `${F}/deployments`, {
    form: { artifactId: fastWeb?.id, environment: 'staging', confirmArtifactId: fastWeb?.id, confirmEnvironment: 'staging', actorToken: 'manager-token' },
    expect: 303,
  }));
  await x('ui: form: deploy error (no token)', 'POST', `${F}/deployments`, { form: { artifactId: fastWeb?.id, environment: '試遊', confirmArtifactId: fastWeb?.id, confirmEnvironment: '試遊', actorToken: '' }, expect: 303 });
  await follow('ui: form decision', await x('ui: form: decision decline trade', 'POST', `${F}/decisions`, {
    form: { variantId: trade.id, verdict: 'declined', reason: 'ビルドが通らない', decidedBy: 'form-user', relatedCommentIds: '', commit: ` ${C.trade} ` },
    expect: 303,
  }));
  await x('ui: form: decision error (adopt without artifact)', 'POST', `${F}/decisions`, { form: { variantId: formVariantId, verdict: 'adopted', reason: 'x', decidedBy: 'x', commit: C.form }, expect: 303 });
  await x('ui: form: malformed urlencoded body', 'POST', `${F}/tides`, { raw: '%%%&&&=&slug=%zz', rawType: 'application/x-www-form-urlencoded', expect: 303 });

  } // end withUi

  // ---------------------------------------------------------------- final reads
  await x('final: overview', 'GET', `/api/projects/${P}/overview?variant=${fast.id}`, { expect: 200 });
  await x('final: autonomous status', 'GET', `/api/projects/${P}/autonomous-adoption`, { headers: HOOK, expect: 200 });
  await x('final: top-rated', 'GET', `/api/projects/${P}/variants/top-rated?min_score=0`, { expect: 200 });
  if (withUi) {
    await x('ui: final page project', 'GET', `/projects/${P}?variant=${fast.id}&view=detail&tab=decision`, { expect: 200 });
    await x('ui: final index', 'GET', '/', { expect: 200 });
  }
  return exchanges;
}
