#!/usr/bin/env node
// Fake Concordia (Cc) for the Conflux parity harness.
//
// Implements every Cc route the Conflux adapters call (src/adapters/cc/*.cpp; the TS reference at 33434b2) with
// deterministic responses, and appends every received request to a JSONL log so two
// implementations can be compared on what they sent to Cc.
//
// Usage as a CLI:  node tools/parity/fake-cc.mjs --port 0 --log /tmp/cc.jsonl
//   prints "fake-cc listening on <port>" once ready.
// Usage as a module: import { startFakeCc } from './fake-cc.mjs'.
import { appendFileSync, writeFileSync } from 'node:fs';
import { createServer } from 'node:http';

/** Route paths the harness configures through CONFLUX_CC_*_PATH. */
export const FAKE_CC_PATHS = Object.freeze({
  projectCodes: '/v1/project-codes', // fixed in cc-project-registry
  harnessSelect: '/v1/harness/conflux/select', // fixed in cc-harness-gateway
  spawn: '/v1/conflux/spawns',
  spawnLookup: '/v1/conflux/spawns/lookup',
  build: '/v1/conflux/builds',
  identity: '/v1/conflux/identity',
  managementEvents: '/v1/management/events', // DEFAULT_MANAGEMENT_EVENTS_PATH
});

/**
 * Registry: PARITY has Cf Flow enabled, NOFLOW is explicitly disabled, NOFIELD is a Cc that has
 * not deployed the conflux_flow field. Any other code is "missing".
 */
const PROJECT_CODES = [
  { code: 'PARITY', name: 'Parity Game', conflux_flow: true },
  { code: 'NOFLOW', name: 'No Flow Game', conflux_flow: false },
  { code: 'NOFIELD', name: 'Legacy Game' },
];

/** Bearer tokens the identity route recognises. */
const IDENTITIES = {
  'manager-token': { actor_id: 'actor-manager', roles: ['manager', 'member'] },
  'member-token': { actor_id: 'actor-member', roles: ['member'] },
};

/** Headers worth comparing between implementations (user-agent etc. are transport noise). */
const LOGGED_HEADERS = ['content-type', 'accept', 'authorization'];

function json(res, status, body) {
  const text = JSON.stringify(body);
  res.writeHead(status, { 'content-type': 'application/json; charset=utf-8', 'content-length': Buffer.byteLength(text) });
  res.end(text);
}

/**
 * Creates the request handler. All state is per instance and depends only on the order of
 * requests, so a deterministic caller gets deterministic answers.
 */
function createHandler(log) {
  let seq = 0;
  let sessionCounter = 0;
  const spawned = new Map(); // idempotency_key -> { session_id, run_id }
  const spawnCalls = new Map(); // idempotency_key -> count
  const managementKeys = new Set();

  return (req, res, raw) => {
    const url = new URL(req.url ?? '/', 'http://fake-cc');
    let body;
    if (raw.length > 0) {
      try {
        body = JSON.parse(raw);
      } catch {
        body = raw;
      }
    }
    const headers = {};
    for (const h of LOGGED_HEADERS) if (req.headers[h] !== undefined) headers[h] = req.headers[h];
    log({ seq: ++seq, method: req.method, path: url.pathname + url.search, headers, ...(body !== undefined ? { body } : {}) });

    const route = `${req.method} ${url.pathname}`;
    switch (route) {
      case `GET ${FAKE_CC_PATHS.projectCodes}`:
        return json(res, 200, { project_codes: PROJECT_CODES });

      case `POST ${FAKE_CC_PATHS.harnessSelect}`: {
        if (!body || typeof body.session_id !== 'string') return json(res, 400, { error: 'session_id required' });
        if (body.session_id.startsWith('reject-')) return json(res, 422, { error: 'unknown session' });
        return json(res, 200, { accepted: true });
      }

      case `POST ${FAKE_CC_PATHS.spawn}`: {
        const key = body?.idempotency_key;
        if (typeof key !== 'string') return json(res, 400, { error: 'idempotency_key required' });
        const calls = (spawnCalls.get(key) ?? 0) + 1;
        spawnCalls.set(key, calls);
        if (typeof body.title === 'string' && body.title.includes('[reject]')) return json(res, 422, { error: 'destination refused the request' });
        // ":flaky-" tasks: the first attempt fails before Cc starts anything (lookup says absent).
        if (key.includes(':flaky-') && calls === 1) return json(res, 503, { error: 'temporarily unavailable' });
        const existing = spawned.get(key);
        const accepted = existing ?? { session_id: `cc-session-${++sessionCounter}`, run_id: `cc-run-${sessionCounter}` };
        spawned.set(key, accepted);
        // ":ghost-" tasks: Cc started the session but the answer was lost (lookup says found).
        if (key.includes(':ghost-') && calls === 1) return json(res, 500, { error: 'response lost' });
        return json(res, existing ? 200 : 201, accepted);
      }

      case `GET ${FAKE_CC_PATHS.spawnLookup}`: {
        const key = url.searchParams.get('idempotency_key') ?? '';
        const found = spawned.get(key);
        return found ? json(res, 200, found) : json(res, 404, { error: 'not found' });
      }

      case `POST ${FAKE_CC_PATHS.build}`: {
        if (!body || typeof body.commit !== 'string') return json(res, 400, { error: 'commit required' });
        // Commits starting with "baddad" are refused, so the harness can exercise failed builds and retries.
        if (body.commit.startsWith('baddad')) return json(res, 422, { error: 'build configuration rejected' });
        return json(res, 202, { accepted: true, build_ref: `cc-build-${body.dedupe_key}` });
      }

      case `GET ${FAKE_CC_PATHS.identity}`: {
        const m = /^Bearer\s+(.+)$/i.exec(req.headers.authorization ?? '');
        const identity = m ? IDENTITIES[m[1]] : undefined;
        if (!m) return json(res, 401, { error: 'missing token' });
        if (!identity) return json(res, 403, { error: 'unknown token' });
        return json(res, 200, identity);
      }

      case `POST ${FAKE_CC_PATHS.managementEvents}`: {
        const key = body?.event_key;
        if (typeof key !== 'string') return json(res, 400, { error: 'event_key required' });
        const created = !managementKeys.has(key);
        managementKeys.add(key);
        return json(res, created ? 201 : 200, { created });
      }

      default:
        return json(res, 404, { error: 'not_found' });
    }
  };
}

/** Starts the fake on `port` (0 = any free port). Resolves to { port, close() }. */
export function startFakeCc({ port = 0, host = '127.0.0.1', logFile } = {}) {
  if (logFile) writeFileSync(logFile, '');
  const entries = [];
  const log = (entry) => {
    entries.push(entry);
    if (logFile) appendFileSync(logFile, `${JSON.stringify(entry)}\n`);
  };
  const handle = createHandler(log);
  const server = createServer((req, res) => {
    const chunks = [];
    req.on('data', (c) => chunks.push(c));
    req.on('end', () => {
      try {
        handle(req, res, Buffer.concat(chunks).toString('utf8'));
      } catch (error) {
        json(res, 500, { error: String(error) });
      }
    });
  });
  return new Promise((resolve, reject) => {
    server.once('error', reject);
    server.listen(port, host, () => {
      const address = server.address();
      resolve({
        port: address.port,
        entries,
        close: () => new Promise((r) => { server.closeAllConnections?.(); server.close(() => r()); }),
      });
    });
  });
}

const isMain = import.meta.url === `file://${process.argv[1]}`;
if (isMain) {
  const args = process.argv.slice(2);
  const opt = (name, fallback) => {
    const i = args.indexOf(name);
    return i >= 0 ? args[i + 1] : fallback;
  };
  const fake = await startFakeCc({ port: Number(opt('--port', '0')), logFile: opt('--log', undefined) });
  process.stdout.write(`fake-cc listening on ${fake.port}\n`);
  const stop = () => void fake.close().then(() => process.exit(0));
  process.once('SIGINT', stop);
  process.once('SIGTERM', stop);
}
