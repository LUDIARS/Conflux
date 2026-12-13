import type { planTideClosure } from '../src/evolution-streams/domain/tide-closure.ts';
import type { ContractOf } from './contract-types.ts';

export default {
  post: (result, tide, _draft, at) => {
    if (!result.ok) return result.error.code === 'invalid_closure' || 'closure failed for a reason other than its input';
    const closed = result.value.tide;
    if (closed.id !== tide.id || closed.slug !== tide.slug || closed.status !== 'closed') return 'closure lost the tide or its closed status';
    if (tide.status === 'closed' && tide.closure) {
      return (result.value.kind === 'already_closed' && JSON.stringify(closed.closure) === JSON.stringify(tide.closure))
        || 'a repeated close rewrote the first closure';
    }
    return (result.value.kind === 'closed' && closed.closure.closedAt === at && closed.closure.reason.length > 0)
      || 'first close did not record its reason and time';
  },
} satisfies ContractOf<typeof planTideClosure>;
