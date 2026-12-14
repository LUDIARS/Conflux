# Web UI (表示・入力 adapter) — 廃止

対応仕様: Pf CF-WEB-001 (`01M2SMDQD5060SPPKSK6QFTSCG`)、CF-DESIGN-001 の Web/Tela 方針。
所属ドメイン: platform-foundation。

**CF-WEB-001 は廃止 (2026-12-13)。** Conflux を TypeScript から C++20 へ移植するにあたり、人間の方針
(2026-12-13:「UI は不要」) で Web UI は C++ 版へ移さなかった。C++ 版の HTTP は JSON API (`/api/**`)・
Cc フック (`/api/hooks/**`)・`/health` だけを提供し、HTML ページ (`GET /`、`/projects/:code`、
`/projects/:code/top-rated`) と `/projects/...` へのフォーム POST は持たない (該当 URL は他の未定義経路と同じく 404)。
業務ルール・履歴・権限判定はもともと use case 側にあり、UI の廃止で業務の振る舞いは変わらない。

## 経緯 (要約)

- 2026-09-18: 人間の指示「Conflux は WebUI と Tela のオーバーレイ UI の両方を持つ。まずは WebUI 対応。スマホにも対応。」
  を受け、SSR HTML + 最小の補助スクリプトの Web UI を TS 版に実装した (`src/adapters/http/html/**`、
  `page-routes.ts`、テスト `tests/adapters/web-ui.test.ts`)。PC はグラフと詳細を並べ、スマホは同じ選択 id を保って
  切り替える。画面状態は URL だけに持つ (`?variant=&view=&tab=&zoom=&compare=`)。
- 2026-09-19〜20: グラフの向き (PC は右向き・スマホは上向き) と既定の表示倍率 (画面に合わせる) を決めた。
- 受入基準案 W-1〜W-5 (幅 320/390/768/1280px、44px タップ領域、16px 入力、label/focus/keyboard、長文・多数ノード・
  空状態・通信失敗) はヘッドレスブラウザの実測と単体テストまで。実機・支援技術・UX 評価は未実施のまま廃止した。
- 2026-12-13: C++ 版へ移植し、Web UI を廃止した。TS 版の実装と本仕様の全文は `33434b2` に残っている
  (`git show 33434b2:spec/feature/web-ui.md`)。

## 今後

Tela オーバーレイ UI は従来どおり後続 (未実装)。追加するときは、同じ use case と読み取りモデル
(`loadProjectOverview` ほか) を呼ぶ表示・入力 adapter として `src/adapters/tela/**` に置き、業務ルール・履歴・
権限判定を UI ごとに複製しない ([overview.md](../architecture/overview.md#表示-adapter-web--tela))。
