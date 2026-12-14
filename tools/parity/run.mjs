#!/usr/bin/env node
// Runs the parity scenario against one Conflux implementation.
//
//   node tools/parity/run.mjs <label> [--with-ui] -- <command...>
//   e.g. node tools/parity/run.mjs cpp -- ./bin/conflux
//        node tools/parity/run.mjs ts -- node ../conflux-ts/src/main.ts   (TS reference: git worktree of 33434b2)
//
// Starts fake-cc and the service (fresh data dir, free ports), runs scenario.mjs, waits for the
// management-feed outbox to drain, stops the service and writes tools/parity/out/<label>/:
//   exchanges.json, cc-requests.json, state.json            raw
//   normalized/{exchanges,cc-requests,state}.json           ids/timestamps replaced
//   coverage.json, meta.json, service.log
import { spawn } from 'node:child_process';
import { existsSync, mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { createServer, request as httpRequest } from 'node:http';
import { tmpdir } from 'node:os';
import { dirname, join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import { FAKE_CC_PATHS, startFakeCc } from './fake-cc.mjs';
import { normalizeRun } from './normalize.mjs';
import { runScenario } from './scenario.mjs';

const HERE = dirname(fileURLToPath(import.meta.url));
const REPO = resolve(HERE, '..', '..');
export const HOOK_TOKEN = 'parity-hook-token-0123456789abcdef0123456789';
const STATE_FILE = 'conflux-state.json';

/** Every route the TS reference registered (the C++ service has the same minus the Web UI), for the coverage report. */
const ROUTES = [
  ['GET', '/health'],
  // JSON API
  ['PUT', '/api/projects/:code'],
  ['POST', '/api/projects/:code/flow-status/refresh'],
  ['GET', '/api/projects/:code/overview'],
  ['POST', '/api/projects/:code/tides'],
  ['GET', '/api/projects/:code/tides'],
  ['POST', '/api/projects/:code/tides/:slug/close'],
  ['POST', '/api/projects/:code/variants'],
  ['GET', '/api/projects/:code/variants/top-rated'],
  ['POST', '/api/projects/:code/variants/:variantId/revisions'],
  ['POST', '/api/projects/:code/variants/:variantId/comments'],
  ['POST', '/api/projects/:code/variants/:variantId/ratings'],
  ['POST', '/api/projects/:code/variants/:id/auto-evaluate'],
  ['POST', '/api/debug/feedback'],
  ['POST', '/api/projects/:code/requests'],
  ['POST', '/api/projects/:code/requests/:requestId/reconcile'],
  ['POST', '/api/projects/:code/selections'],
  ['POST', '/api/projects/:code/builds/:buildId/retry'],
  ['POST', '/api/projects/:code/deployments'],
  ['POST', '/api/projects/:code/decisions'],
  ['PUT', '/api/projects/:code/autonomous-adoption/policy'],
  ['GET', '/api/projects/:code/autonomous-adoption'],
  ['POST', '/api/hooks/build-events'],
  ['POST', '/api/hooks/playtest-results'],
  ['POST', '/api/hooks/integration'],
  ['POST', '/api/hooks/proposals'],
  // Web UI (only with --with-ui)
  ['GET', '/', 'ui'],
  ['GET', '/projects/:code', 'ui'],
  ['GET', '/projects/:code/top-rated', 'ui'],
  ['POST', '/projects/:code/flow-status/refresh', 'ui'],
  ['POST', '/projects/:code/tides', 'ui'],
  ['POST', '/projects/:code/variants', 'ui'],
  ['POST', '/projects/:code/variants/:variantId/revisions', 'ui'],
  ['POST', '/projects/:code/variants/:variantId/comments', 'ui'],
  ['POST', '/projects/:code/variants/:variantId/ratings', 'ui'],
  ['POST', '/projects/:code/requests', 'ui'],
  ['POST', '/projects/:code/requests/:requestId/reconcile', 'ui'],
  ['POST', '/projects/:code/builds/:buildId/retry', 'ui'],
  ['POST', '/projects/:code/deployments', 'ui'],
  ['POST', '/projects/:code/decisions', 'ui'],
];

const segments = (path) => path.split('?')[0].split('/').filter(Boolean);

function routeOf(method, path) {
  const parts = segments(path);
  for (const [m, pattern] of ROUTES) {
    const segs = segments(pattern);
    if (m !== method || segs.length !== parts.length) continue;
    if (segs.every((s, i) => s.startsWith(':') || s === parts[i])) return `${m} ${pattern}`;
  }
  return undefined;
}

function freePort() {
  return new Promise((res, rej) => {
    const s = createServer();
    s.once('error', rej);
    s.listen(0, '127.0.0.1', () => {
      const { port } = s.address();
      s.close(() => res(port));
    });
  });
}

const sleep = (ms) => new Promise((r) => setTimeout(r, ms));

function getHealth(port) {
  return new Promise((res) => {
    const req = httpRequest({ host: '127.0.0.1', port, path: '/health', headers: { host: `127.0.0.1:${port}` }, agent: false }, (r) => {
      r.resume();
      r.on('end', () => res(r.statusCode));
    });
    req.on('error', () => res(0));
    req.setTimeout(1000, () => req.destroy());
    req.end();
  });
}

function readState(dataDir) {
  const path = join(dataDir, STATE_FILE);
  if (!existsSync(path)) return undefined;
  try {
    return JSON.parse(readFileSync(path, 'utf8'));
  } catch {
    return undefined; // mid-write; the caller polls again
  }
}

function pendingSignals(state) {
  const signals = state?.collections?.signals;
  return Array.isArray(signals) ? signals.filter((s) => s.status === 'pending').length : 0;
}

async function main() {
  const argv = process.argv.slice(2);
  const sep = argv.indexOf('--');
  const head = sep >= 0 ? argv.slice(0, sep) : argv;
  const command = sep >= 0 ? argv.slice(sep + 1) : [];
  const withUi = head.includes('--with-ui');
  const label = head.find((a) => !a.startsWith('--'));
  if (!label || command.length === 0 || !/^[A-Za-z0-9._-]+$/.test(label)) {
    process.stderr.write('usage: node tools/parity/run.mjs <label> [--with-ui] -- <command...>\n');
    process.exit(2);
  }
  const outDir = join(HERE, 'out', label);
  rmSync(outDir, { recursive: true, force: true });
  mkdirSync(join(outDir, 'normalized'), { recursive: true });
  const work = mkdtempSync(join(tmpdir(), `conflux-parity-${label}-`));
  const dataDir = join(work, 'data');
  const ccLog = join(outDir, 'cc-requests.jsonl');

  const windowFrom = Date.now() - 2000;
  const fake = await startFakeCc({ port: 0, logFile: ccLog });
  const port = await freePort();

  const env = {};
  for (const [k, v] of Object.entries(process.env)) {
    if (k.startsWith('CONFLUX_') || k === 'CONCORDIA_URL' || k === 'LUDIARS_ALLOWED_HOSTS') continue;
    env[k] = v;
  }
  Object.assign(env, {
    CONFLUX_DATA_DIR: dataDir,
    CONFLUX_HOST: '127.0.0.1',
    CONFLUX_PORT: String(port),
    CONFLUX_CC_URL: `http://127.0.0.1:${fake.port}`,
    CONFLUX_CC_TIMEOUT_MS: '2000',
    CONFLUX_CC_SPAWN_PATH: FAKE_CC_PATHS.spawn,
    CONFLUX_CC_SPAWN_LOOKUP_PATH: FAKE_CC_PATHS.spawnLookup,
    CONFLUX_CC_BUILD_PATH: FAKE_CC_PATHS.build,
    CONFLUX_CC_IDENTITY_PATH: FAKE_CC_PATHS.identity,
    CONFLUX_CC_MANAGEMENT_EVENTS_PATH: FAKE_CC_PATHS.managementEvents,
    CONFLUX_MODE: 'org',
    CONFLUX_HOOK_TOKEN: HOOK_TOKEN,
    // Augur contract runtime logs (TS build) go to the temp dir, not the repo.
    VESTIGIUM_LOGS_DIR: join(work, 'logs'),
  });

  const logChunks = [];
  const child = spawn(command[0], command.slice(1), { cwd: REPO, env, stdio: ['ignore', 'pipe', 'pipe'] });
  child.stdout.on('data', (c) => logChunks.push(c));
  child.stderr.on('data', (c) => logChunks.push(c));
  let exited = null;
  const exitPromise = new Promise((r) => child.on('exit', (code, signal) => { exited = { code, signal }; r(exited); }));
  child.on('error', (error) => { logChunks.push(Buffer.from(`spawn error: ${error.message}\n`)); });

  const cleanup = async () => {
    if (!exited) {
      child.kill('SIGTERM');
      const t = setTimeout(() => child.kill('SIGKILL'), 5000);
      await exitPromise;
      clearTimeout(t);
    }
    await fake.close();
    writeFileSync(join(outDir, 'service.log'), Buffer.concat(logChunks));
  };

  try {
    const deadline = Date.now() + 30_000;
    while ((await getHealth(port)) !== 200) {
      if (exited) throw new Error(`service exited before becoming healthy (${JSON.stringify(exited)}); see service.log`);
      if (Date.now() > deadline) throw new Error('service did not answer /health within 30s');
      await sleep(100);
    }
    process.stderr.write(`[parity] ${label}: service up on ${port}, fake-cc on ${fake.port}; running scenario${withUi ? ' (with UI)' : ''}\n`);
    const exchanges = await runScenario({ port, hookToken: HOOK_TOKEN, withUi });

    // The outbox is drained by a 10 s timer; wait until nothing is pending so state and the Cc
    // log are complete regardless of when the timer fired.
    const drainDeadline = Date.now() + 45_000;
    let state = readState(dataDir);
    while (pendingSignals(state) > 0 && Date.now() < drainDeadline) {
      await sleep(250);
      state = readState(dataDir) ?? state;
    }
    if (pendingSignals(state) > 0) process.stderr.write(`[parity] warning: ${pendingSignals(state)} management signals still pending\n`);
    await sleep(300); // let the last delivery's state write land

    await cleanup();
    state = readState(dataDir);
    const windowTo = Date.now() + 2000;

    const ccRequests = fake.entries;
    writeFileSync(join(outDir, 'exchanges.json'), `${JSON.stringify(exchanges, null, 2)}\n`);
    writeFileSync(join(outDir, 'cc-requests.json'), `${JSON.stringify(ccRequests, null, 2)}\n`);
    writeFileSync(join(outDir, 'state.json'), `${JSON.stringify(state ?? null, null, 2)}\n`);

    const replacements = [];
    for (const h of ['127.0.0.1', 'localhost', '[::1]']) {
      replacements.push([`${h}:${port}`, `${h}:<conflux-port>`], [`${h}:${fake.port}`, `${h}:<cc-port>`]);
    }
    const norm = normalizeRun({
      exchanges,
      ccRequests,
      state,
      window: { from: windowFrom, to: windowTo },
      replacements,
      managementPath: FAKE_CC_PATHS.managementEvents,
    });
    writeFileSync(join(outDir, 'normalized', 'exchanges.json'), `${JSON.stringify(norm.exchanges, null, 2)}\n`);
    writeFileSync(join(outDir, 'normalized', 'cc-requests.json'), `${JSON.stringify(norm.ccRequests, null, 2)}\n`);
    writeFileSync(join(outDir, 'normalized', 'state.json'), `${JSON.stringify(norm.state, null, 2)}\n`);

    // Coverage: statuses per route, and routes that never succeeded.
    const coverage = {};
    for (const [m, p, group] of ROUTES) if (withUi || group !== 'ui') coverage[`${m} ${p}`] = {};
    const unmatched = {};
    for (const e of exchanges) {
      const key = routeOf(e.request.method, e.request.path);
      const bucket = key && coverage[key] ? coverage[key] : (unmatched[`${e.request.method} ${e.request.path.split('?')[0]}`] ??= {});
      bucket[e.response.status] = (bucket[e.response.status] ?? 0) + 1;
    }
    const neverOk = Object.entries(coverage).filter(([, s]) => !Object.keys(s).some((c) => c >= 200 && c < 400)).map(([k]) => k);
    const unexpected = exchanges.filter((e) => e.expect !== null && e.expect !== e.response.status)
      .map((e) => ({ i: e.i, name: e.name, expected: e.expect, got: e.response.status, body: e.response.body }));
    writeFileSync(join(outDir, 'coverage.json'), `${JSON.stringify({ routes: coverage, nonRouteRequests: unmatched, neverSucceeded: neverOk, unexpectedStatuses: unexpected }, null, 2)}\n`);
    writeFileSync(join(outDir, 'meta.json'), `${JSON.stringify({
      label, command, withUi, servicePort: port, ccPort: fake.port, window: { from: windowFrom, to: windowTo },
      exit: exited, exchanges: exchanges.length, ccRequests: ccRequests.length, pendingSignals: pendingSignals(state),
    }, null, 2)}\n`);

    process.stderr.write(`[parity] ${label}: ${exchanges.length} exchanges, ${ccRequests.length} Cc requests -> ${outDir}\n`);
    if (neverOk.length) process.stderr.write(`[parity] routes without a 2xx/3xx response: ${neverOk.join(', ')}\n`);
    if (unexpected.length) {
      process.stderr.write(`[parity] ${unexpected.length} exchanges returned a status other than the scenario expected:\n`);
      for (const u of unexpected) process.stderr.write(`  #${u.i} ${u.name}: expected ${u.expected}, got ${u.got}\n`);
    }
  } catch (error) {
    await cleanup();
    process.stderr.write(`[parity] ${label} failed: ${error instanceof Error ? error.stack : String(error)}\n`);
    process.exitCode = 1;
  } finally {
    rmSync(work, { recursive: true, force: true });
  }
}

await main();
