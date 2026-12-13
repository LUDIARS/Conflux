import { timingSafeEqual } from 'node:crypto';
import type { ConfluxMode } from '../config/load-config.ts';
import type { HttpRequest, HttpResponse } from './http-types.ts';
import { bearerToken } from './request-parsing.ts';
import { jsonResponse } from './responses.ts';

const LOOPBACK_PEERS = new Set(['127.0.0.1', '::1', '::ffff:127.0.0.1']);

function fromLoopback(req: HttpRequest): boolean {
  return req.remoteAddress !== undefined && LOOPBACK_PEERS.has(req.remoteAddress);
}

export interface HookAccess {
  readonly hookToken: string | undefined;
  readonly mode: ConfluxMode;
}

/**
 * Trusted machine routes. Host / Origin admission (host-origin-guard) has already run.
 * - CONFLUX_HOOK_TOKEN set (either mode): every caller, loopback included, must present it
 *   as a Bearer token; otherwise 401.
 * - Unset in `org` mode: hook intake is closed (503).
 * - Unset in `solo` mode (personal product on this PC): only loopback callers that send no
 *   Authorization header are admitted. A loopback caller sending credentials gets 401
 *   (there is nothing to match); any other peer, including an unknown one, gets 503.
 */
export function checkHookToken(req: HttpRequest, access: HookAccess): HttpResponse | undefined {
  const expected = access.hookToken;
  if (!expected) {
    if (access.mode !== 'solo' || !fromLoopback(req)) {
      return jsonResponse(503, {
        error: 'hook_intake_not_configured',
        message: access.mode === 'solo'
          ? 'ソロモードで CONFLUX_HOOK_TOKEN が未設定のため、この PC の中 (loopback) からのトークン無しの要求だけを受け付けます'
          : 'CONFLUX_HOOK_TOKEN が未設定のためフックを受け付けません',
      });
    }
    if (req.headers['authorization'] !== undefined) return jsonResponse(401, { error: 'unauthenticated' });
    return undefined;
  }
  const given = Buffer.from(bearerToken(req) ?? '');
  const secret = Buffer.from(expected);
  if (given.length !== secret.length || !timingSafeEqual(given, secret)) return jsonResponse(401, { error: 'unauthenticated' });
  return undefined;
}
