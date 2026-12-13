import type { TopRatedView } from '../../../adoption-decisions/application/top-rated-variants.ts';
import type { TopRatedVariant } from '../../../adoption-decisions/domain/top-rated.ts';
import { esc } from './escape.ts';
import { page } from './layout.ts';
import { projectViewHref, parseProjectView } from './view-state.ts';

const VERDICT_LABEL: Readonly<Record<string, string>> = { adopted: '採用', declined: '見送り', held: '保留' };

function decisionText(entry: TopRatedVariant): string {
  const d = entry.latestDecision;
  if (!d) return '<span class="muted">判断なし</span>';
  return `${esc(VERDICT_LABEL[d.verdict] ?? d.verdict)} <span class="muted small">(${esc(d.decidedBy)} / ${esc(d.origin)}, ${esc(d.decidedAt)})</span>`;
}

function row(projectCode: string, entry: TopRatedVariant): string {
  const href = projectViewHref(projectCode, parseProjectView(new URLSearchParams()), { variantId: entry.variantId, view: 'detail' });
  const tide = entry.tideStatus === 'closed'
    ? `${esc(entry.tideTitle)} <span class="badge closed-badge">閉じた潮流</span>`
    : esc(entry.tideTitle);
  return `<tr><td><a href="${esc(href)}">${esc(entry.variantTitle)}</a></td><td>${tide}</td>
<td>${(entry.averageScore * 100).toFixed(1)}%</td><td>${entry.ratingCount}</td><td>${decisionText(entry)}</td>
<td><code>${esc(entry.targetCommit.slice(0, 12))}</code></td></tr>`;
}

/** Best-rated variants of one project, separate from the graph (CF-TOP-RATED-001). */
export function renderTopRatedPage(view: TopRatedView): string {
  const code = encodeURIComponent(view.projectCode);
  const table = view.variants.length === 0
    ? `<div class="empty"><p class="muted">平均 ${(view.minScore * 100).toFixed(0)}% 以上の評価が付いた亜流はまだありません。</p></div>`
    : `<div class="table-scroll"><table><thead><tr><th>亜流</th><th>潮流</th><th>平均評価</th><th>評価件数</th><th>採否 (最新)</th><th>対象コミット</th></tr></thead>
<tbody>${view.variants.map((entry) => row(view.projectCode, entry)).join('')}</tbody></table></div>`;
  return page(
    `評価の高い実装 — ${view.projectName}`,
    `<header class="topbar"><nav class="crumbs" aria-label="現在地"><a href="/">プロジェクト一覧</a><span aria-hidden="true"> / </span><a href="/projects/${esc(code)}">${esc(view.projectName)}</a><span aria-hidden="true"> / </span><span aria-current="page">評価の高い実装</span></nav></header>
<main id="main" class="index"><section class="pane"><h2>評価の高い実装</h2>
<p class="muted small">各亜流の最新記録コミットの最新ビルドに付いた有効な評価を 0〜100% に正規化した平均。平均 ${(view.minScore * 100).toFixed(0)}% 以上、上位 ${view.limit} 件。</p>
${table}</section></main>`,
  );
}
