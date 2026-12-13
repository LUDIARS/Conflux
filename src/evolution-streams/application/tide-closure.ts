import { queueStoredSignal, type SignalQueueDeps } from '../../cc-management-feed/application/signal-use-cases.ts';
import { tideClosedSignal } from '../../cc-management-feed/domain/outcome-signals.ts';
import { requireWorkspace } from '../../project-workspaces/application/workspace-use-cases.ts';
import { fail, type Result } from '../../shared/result.ts';
import { serialByKey } from '../../shared/serial-by-key.ts';
import { planTideClosure, type TideClosureDraft, type TideClosurePlan } from '../domain/tide-closure.ts';
import type { FlowDeps } from './flow-use-cases.ts';

export type TideClosureDeps = FlowDeps & SignalQueueDeps;

/**
 * Closes the tide named by slug and queues `tide-closed` for the Cc management feed after the
 * save. A repeated close returns the first closure and re-queues its (idempotent) signal, so a
 * failed outbox write is repaired by the retry.
 */
export async function closeTide(
  deps: TideClosureDeps,
  projectCode: string,
  slug: string,
  draft: TideClosureDraft,
): Promise<Result<TideClosurePlan>> {
  return serialByKey(deps.workspaces, projectCode, async () => {
    const workspace = await requireWorkspace(deps.workspaces, projectCode);
    if (!workspace.ok) return workspace;
    const tide = (await deps.tides.listByProject(projectCode)).find((entry) => entry.slug === slug);
    if (!tide) return fail('tide_not_found', `潮流 ${slug} はこのプロジェクトにありません`);
    const planned = planTideClosure(tide, draft, deps.clock.now());
    if (!planned.ok) return planned;
    if (planned.value.kind === 'closed') await deps.tides.put(planned.value.tide);
    await queueStoredSignal(deps, tideClosedSignal(planned.value.tide));
    return planned;
  });
}
