import assert from 'node:assert/strict';
import { request as httpRequest } from 'node:http';
import type { AddressInfo } from 'node:net';
import { describe, it } from 'node:test';
import { ConfigError, type ConfluxMode, loadConfig } from '../../src/adapters/config/load-config.ts';
import { createApp } from '../../src/adapters/http/create-app.ts';
import { checkHookToken } from '../../src/adapters/http/hook-auth.ts';
import type { HttpRequest } from '../../src/adapters/http/http-types.ts';
import { createNodeServer } from '../../src/adapters/http/node-server.ts';
import { HOOK_TOKEN, testDeps } from '../support/fixtures.ts';
import { seedProject } from '../support/seed.ts';

const LOOPBACK = ['127.0.0.1', '::1', '::ffff:127.0.0.1'];
const REMOTE = ['192.168.1.20', '10.0.0.5', '::ffff:192.168.1.20', '127.0.0.2', undefined];
const baseEnv = { CONFLUX_DATA_DIR: 'data', CONFLUX_HOST: '127.0.0.1', CONFLUX_PORT: '4350', CONFLUX_CC_TIMEOUT_MS: '5000', CONCORDIA_URL: 'http://localhost:11111' };

function hookRequest(remoteAddress: string | undefined, authorization?: string): HttpRequest {
  return {
    method: 'POST', path: '/api/hooks/proposals', query: new URLSearchParams(), body: '',
    headers: authorization === undefined ? {} : { authorization },
    ...(remoteAddress === undefined ? {} : { remoteAddress }),
  };
}

const statusOf = (req: HttpRequest, mode: ConfluxMode, hookToken: string | undefined) =>
  checkHookToken(req, { mode, hookToken })?.status ?? 'admitted';

describe('CONFLUX_MODE', () => {
  it('defaults to org and accepts solo / org', () => {
    assert.equal(loadConfig(baseEnv).mode, 'org');
    assert.equal(loadConfig({ ...baseEnv, CONFLUX_MODE: 'solo' }).mode, 'solo');
    assert.equal(loadConfig({ ...baseEnv, CONFLUX_MODE: 'org' }).mode, 'org');
  });

  it('refuses any other value at startup', () => {
    for (const value of ['SOLO', 'personal', 'team', 'organization']) {
      assert.throws(() => loadConfig({ ...baseEnv, CONFLUX_MODE: value }), ConfigError, value);
    }
  });
});

describe('checkHookToken in org mode', () => {
  it('keeps hook intake closed with 503 when no token is set, loopback included', () => {
    for (const peer of [...LOOPBACK, ...REMOTE]) {
      const res = checkHookToken(hookRequest(peer), { mode: 'org', hookToken: undefined });
      assert.equal(res?.status, 503, String(peer));
      assert.equal(JSON.parse(res?.body ?? '{}').error, 'hook_intake_not_configured');
    }
  });

  it('matches the Bearer token when one is set', () => {
    assert.equal(statusOf(hookRequest('127.0.0.1'), 'org', HOOK_TOKEN), 401);
    assert.equal(statusOf(hookRequest('127.0.0.1', 'Bearer wrong'), 'org', HOOK_TOKEN), 401);
    assert.equal(statusOf(hookRequest('127.0.0.1', `Bearer ${HOOK_TOKEN}`), 'org', HOOK_TOKEN), 'admitted');
    assert.equal(statusOf(hookRequest('192.168.1.20', `Bearer ${HOOK_TOKEN}`), 'org', HOOK_TOKEN), 'admitted');
  });
});

describe('checkHookToken in solo mode', () => {
  it('admits loopback callers that send no Authorization header when no token is set', () => {
    for (const peer of LOOPBACK) assert.equal(statusOf(hookRequest(peer), 'solo', undefined), 'admitted', peer);
  });

  it('keeps non-loopback and unknown peers closed with 503 when no token is set', () => {
    for (const peer of REMOTE) {
      const res = checkHookToken(hookRequest(peer), { mode: 'solo', hookToken: undefined });
      assert.equal(res?.status, 503, String(peer));
      assert.equal(JSON.parse(res?.body ?? '{}').error, 'hook_intake_not_configured');
    }
  });

  it('refuses loopback callers that send credentials when no token is set', () => {
    assert.equal(statusOf(hookRequest('127.0.0.1', `Bearer ${HOOK_TOKEN}`), 'solo', undefined), 401);
    assert.equal(statusOf(hookRequest('::1', 'Bearer anything'), 'solo', undefined), 401);
  });

  it('requires the token even from loopback when one is set', () => {
    assert.equal(statusOf(hookRequest('127.0.0.1'), 'solo', HOOK_TOKEN), 401);
    assert.equal(statusOf(hookRequest('127.0.0.1', 'Bearer wrong'), 'solo', HOOK_TOKEN), 401);
    assert.equal(statusOf(hookRequest('127.0.0.1', `Bearer ${HOOK_TOKEN}`), 'solo', HOOK_TOKEN), 'admitted');
  });
});

function post(port: number, path: string, headers: Record<string, string>, body: object): Promise<{ status: number; body: string }> {
  const payload = JSON.stringify(body);
  return new Promise((resolve, reject) => {
    const req = httpRequest({
      host: '127.0.0.1', port, path, method: 'POST',
      headers: { 'content-type': 'application/json', 'content-length': String(Buffer.byteLength(payload)), ...headers },
    }, (res) => {
      let text = '';
      res.setEncoding('utf8');
      res.on('data', (chunk: string) => (text += chunk));
      res.on('end', () => resolve({ status: res.statusCode ?? 0, body: text }));
    });
    req.on('error', reject);
    req.end(payload);
  });
}

describe('node server hook intake without a token', () => {
  const proposal = { projectCode: 'KD', proposalId: 'gen5-1', title: 'Gen5', summary: 'from Concordia', origin: 'ai', evidence: [] };

  async function withServer(mode: ConfluxMode, run: (port: number) => Promise<void>): Promise<void> {
    const { deps } = testDeps();
    await seedProject(deps);
    const config = loadConfig({ ...baseEnv, CONFLUX_MODE: mode });
    const server = createNodeServer(createApp({ ...deps, hookToken: undefined, mode: config.mode }), config.access, () => {});
    await new Promise<void>((resolve) => server.listen(0, '127.0.0.1', resolve));
    try {
      await run((server.address() as AddressInfo).port);
    } finally {
      await new Promise<void>((resolve) => server.close(() => resolve()));
    }
  }

  it('solo: accepts a loopback proposal with no token while the Host / Origin guard still applies', async () => {
    await withServer('solo', async (port) => {
      const created = await post(port, '/api/hooks/proposals', { host: '127.0.0.1:4350' }, proposal);
      assert.equal(created.status, 201, created.body);
      assert.equal((await post(port, '/api/hooks/proposals', { host: '127.0.0.1:4350', authorization: 'Bearer stray' }, proposal)).status, 401);
      assert.equal((await post(port, '/api/hooks/proposals', { host: 'rebind.evil.test' }, proposal)).status, 403);
      assert.equal((await post(port, '/api/hooks/proposals', { host: '127.0.0.1:4350', origin: 'https://evil.test' }, proposal)).status, 403);
    });
  });

  it('org: refuses the same loopback proposal with 503', async () => {
    await withServer('org', async (port) => {
      assert.equal((await post(port, '/api/hooks/proposals', { host: '127.0.0.1:4350' }, proposal)).status, 503);
    });
  });
});
