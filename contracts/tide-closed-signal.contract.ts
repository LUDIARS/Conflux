import type { tideClosedSignal } from '../src/cc-management-feed/domain/outcome-signals.ts';
import type { ContractOf } from './contract-types.ts';

export default {
  post: (signal, tide) => (
    signal.eventKey === `cf:tide-closed:${tide.id}` && signal.kind === 'tide-closed'
    && signal.projectCode === tide.projectCode && signal.targetKey === `tide/${tide.id}`
    && signal.origin === tide.closure.origin && signal.observedAt === tide.closure.closedAt
    && signal.summary.includes(tide.title.replace(/\s+/g, ' ').trim().slice(0, 64)) && signal.summary.length <= 2000
  ) || 'tide-closed signal lost its closure context',
} satisfies ContractOf<typeof tideClosedSignal>;
