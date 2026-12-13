import { fail, ok, type Result } from '../../shared/result.ts';
import type { ProposalOrigin, Tide, TideClosure } from './model.ts';
import { contract } from '#augur-contract-runtime'; /* augur-inject:import:0a042927 */
import augurContract_ad4649b9 from '../../../contracts/plan-tide-closure.contract.ts'; /* augur-inject:contract-predicate:f1fcc7a6 */

export interface TideClosureDraft {
  readonly reason: string;
  readonly origin: ProposalOrigin;
  readonly closedBy: string;
}

export const CLOSURE_REASON_LIMIT = 2000;
export const CLOSED_BY_LIMIT = 256;

export type TideClosurePlan =
  | { readonly kind: 'closed'; readonly tide: Tide & { readonly closure: TideClosure } }
  | { readonly kind: 'already_closed'; readonly tide: Tide & { readonly closure: TideClosure } };

/**
 * Closes a tide judged to have no prospect (CF-TIDE-CLOSE-001). Closing is one-way and
 * idempotent: a tide that is already closed keeps its first closure, whatever the new draft says.
 */
export function planTideClosure(tide: Tide, draft: TideClosureDraft, at: string): Result<TideClosurePlan> {
  const reason = draft.reason.trim();
  const closedBy = draft.closedBy.trim();
  if (!reason || draft.reason.length > CLOSURE_REASON_LIMIT || !closedBy || draft.closedBy.length > CLOSED_BY_LIMIT
    || (draft.origin !== 'human' && draft.origin !== 'ai' && draft.origin !== 'system')) {
    return fail('invalid_closure', `理由は 1〜${CLOSURE_REASON_LIMIT} 文字、閉じた主体は 1〜${CLOSED_BY_LIMIT} 文字、origin は human|ai|system で指定してください`);
  }
  if (tide.status === 'closed' && tide.closure) return ok({ kind: 'already_closed', tide: { ...tide, closure: tide.closure } });
  return ok({
    kind: 'closed',
    tide: { ...tide, status: 'closed', closure: { reason, origin: draft.origin, closedBy, closedAt: at } },
  });
}
// @ts-expect-error augur-inject
planTideClosure = contract(planTideClosure, { ...augurContract_ad4649b9, contractId: 'C-25', mode: 'observe', sample: 1, where: 'src/evolution-streams/domain/tide-closure.ts:21', rule: 'contract-wrap', id: 'ad4649b9' }); /* augur-inject:contract-wrap:ad4649b9 */
