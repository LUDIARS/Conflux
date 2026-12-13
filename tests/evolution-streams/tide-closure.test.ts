import assert from 'node:assert/strict';
import { describe, it } from 'node:test';
import { countActiveVariants } from '../../src/evolution-streams/application/proposal-intake.ts';
import type { Tide, Variant } from '../../src/evolution-streams/domain/model.ts';
import { tideStatus, withTideStatus } from '../../src/evolution-streams/domain/model.ts';
import { planProposal, type ProposalDraft } from '../../src/evolution-streams/domain/proposal-rules.ts';
import { planTideClosure } from '../../src/evolution-streams/domain/tide-closure.ts';
import { unwrap } from '../support/seed.ts';

const at = '2026-12-13T00:00:00.000Z';
const legacyTide: Tide = { id: 'tide-1', projectCode: 'KD', slug: 'rush', title: '速攻', concept: '短期決着', createdAt: at };
const draft = { reason: '試遊で面白さが伸びない', origin: 'ai' as const, closedBy: 'calliope' };

describe('tide closure (C-25)', () => {
  it('reads legacy rows without a status as open', () => {
    assert.equal(tideStatus(legacyTide), 'open');
    assert.equal(withTideStatus(legacyTide).status, 'open');
  });

  it('records reason, origin, actor and time, then keeps the first closure on repeats', () => {
    const first = unwrap(planTideClosure(legacyTide, draft, at));
    assert.equal(first.kind, 'closed');
    assert.equal(first.tide.status, 'closed');
    assert.deepEqual(first.tide.closure, { reason: draft.reason, origin: 'ai', closedBy: 'calliope', closedAt: at });

    const again = unwrap(planTideClosure(first.tide, { reason: '別の理由', origin: 'human', closedBy: 'director' }, '2026-12-14T00:00:00.000Z'));
    assert.equal(again.kind, 'already_closed');
    assert.deepEqual(again.tide.closure, first.tide.closure);
  });

  it('rejects empty or oversized reasons and actors', () => {
    for (const bad of [
      { ...draft, reason: '  ' },
      { ...draft, reason: 'x'.repeat(2001) },
      { ...draft, closedBy: '' },
      { ...draft, closedBy: 'x'.repeat(257) },
    ]) {
      const result = planTideClosure(legacyTide, bad, at);
      assert.equal(result.ok, false);
      if (!result.ok) assert.equal(result.error.code, 'invalid_closure');
    }
    assert.equal(planTideClosure(legacyTide, { ...draft, reason: 'x'.repeat(2000), closedBy: 'y'.repeat(256) }, at).ok, true);
  });
});

describe('proposals against closed tides', () => {
  const closed = unwrap(planTideClosure(legacyTide, draft, at)).tide;
  const proposed: Variant = {
    id: 'variant-1', projectCode: 'KD', tideId: closed.id, slug: 'p-1', title: '提案', concept: '要約', rules: [],
    proposal: { id: 'di-1', origin: 'ai', evidence: [] }, createdAt: at,
  };
  const base = (proposal: ProposalDraft, variants: readonly Variant[] = []) => planProposal({
    draft: proposal, tides: [closed], variants, activeCount: 0, limit: 3, variantSlug: 'p-2',
    tideStamp: { id: 'tide-2', at }, variantStamp: { id: 'variant-2', at },
  });
  const proposal: ProposalDraft = { proposalId: 'di-2', projectCode: 'KD', title: '新案', summary: '要約', targetTide: 'rush', origin: 'ai', evidence: [] };

  it('refuses a new proposal with tide_closed', () => {
    const result = base(proposal);
    assert.equal(result.ok, false);
    if (!result.ok) assert.equal(result.error.code, 'tide_closed');
  });

  it('still answers a replay of an earlier proposal with its variant', () => {
    const result = unwrap(base({ ...proposal, proposalId: 'di-1' }, [proposed]));
    assert.equal(result.kind, 'existing');
    assert.equal(result.variant.id, proposed.id);
  });

  it('does not count variants of a closed tide as active', () => {
    const open: Variant = { ...proposed, id: 'variant-3', tideId: 'tide-open' };
    const openTide: Tide = { ...legacyTide, id: 'tide-open', slug: 'open' };
    assert.equal(countActiveVariants([proposed, open], [], [closed, openTide]), 1);
    assert.equal(countActiveVariants([proposed, open], [], [legacyTide, openTide]), 2);
  });
});
