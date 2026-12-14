# 進化の流れ (evolution-streams)

対応仕様: CF-FLOW-001 潮流・亜流・本流と改修履歴 / CF-GRAPH-001 進化方向性のグラフビュー。価値: CF-UX-2, CF-UX-4。

## 所有

潮流 (Tide)・亜流 (Variant)・改修 (Revision)・分岐関係・コンセプト・ルール変更の意味。
Git ブランチの物理操作と PR 審査は所有しない。グラフは状態の投影 (`projectFlowGraph`)。

## 不変条件

- 潮流の識別名はプロジェクト内で一意、亜流の識別名は潮流内で一意。`main` は予約語 (C-1)。
- 改修は 1 つの亜流にだけ追記される。ルール変更は変更前の内容が現在と一致する場合だけ適用する (C-2)。
- 分岐元はプロジェクト内の亜流に限る。潮流をまたぐ分岐は許す。
- 本流ブランチ名は `BranchNamingPolicy` (プロジェクト設定) から導く。未設定なら表示・選択しない。
- グラフは分岐辺と合流辺を保ち、木に限定しない (C-3)。
- 亜流の「対象版」は最新のコミット付き改修のコミット (`targetCommitOf`)。
- 潮流は `status` (`open` / `closed`) を持つ。状態の無い既存行は `open` として読む (`tideStatus`)。
  閉じた潮流はグラフから消さず、閉じた記録 `closure` と一緒に表示する (CF-TIDE-CLOSE-001)。

## 潮流を閉じる (CF-TIDE-CLOSE-001)

2026-12-13 Gen5 ループ。PO 役 (Calliope) が可能性が無いと判断した潮流を閉じ、その判断を記録する。

- `POST /api/projects/:code/tides/:slug/close` (フック認証。`CONFLUX_HOOK_TOKEN` 設定時は
  `Authorization: Bearer <CONFLUX_HOOK_TOKEN>` 必須で不一致 401。未設定時、組織モードは 503、ソロモードは loopback からの
  `Authorization` 無しの要求だけを受け、それ以外は 503。[認証](../architecture/cc-integration.md#認証))。body `{reason: string (1〜2000), origin: "human"|"ai"|"system", closedBy: string (1〜256)}`。
- 応答 200 `{tide, closure: {reason, origin, closedBy, closedAt}, alreadyClosed: boolean}`。
  閉じた潮流への再送も 200 で、最初の `closure` をそのまま返す (内容が違っても上書きしない。`alreadyClosed: true`)。
- エラー: slug が `main` (予約語) または形式違反、`origin` が不正、文字列でない項目は 400 `bad_request`。
  理由・主体の長さ違反は 400 `invalid_closure`。プロジェクト不在は 404 `project_not_found`、潮流不在は 404 `tide_not_found`。
- 閉じることは一方向。再開する口は持たない。
- 閉じた潮流には改善提案 (`/api/hooks/proposals`) から新しい亜流を作らず 409 `tide_closed` を返す。
  同じ `proposalId` の再送は既存の亜流を返す ([autonomous-adoption](autonomous-adoption.md#提案受付))。
  手動の亜流作成 (`POST /api/projects/:code/variants`) は制限しない。
- 閉じた潮流の亜流は提案受付のアクティブ数 (`maxActiveVariants`) に数えない。
- 保存後に Cc マネジメント変更列へ `kind=tide-closed` を積む ([cc-management-feed](cc-management-feed.md))。
- 読み取り: `GET /api/projects/:code/tides` は `{tides: Tide[]}` を返し、各潮流に `status` と (閉じていれば) `closure` を付ける。
  `GET /api/projects/:code/overview` の `tides` と `graph` (潮流ノードの `closed: true`) も同じ状態を出す。
  (TS 版の Web UI は閉じた潮流を「閉じた潮流」と理由付きで表示していた。C++ 版は Web UI を持たない。)

## 実装

| 役割 | ファイル |
|---|---|
| 型 | `src/evolution-streams/domain/model.{hpp,cpp}` |
| 識別名・ブランチ命名 | `domain/slug.{hpp,cpp}`, `domain/branch-naming.{hpp,cpp}` |
| 作成・改修規則 | `domain/flow-rules.{hpp,cpp}` |
| 比較 | `domain/variant-comparison.{hpp,cpp}` |
| グラフ投影と配置 | `domain/flow-graph.{hpp,cpp}`, `domain/graph-layout.{hpp,cpp}` |
| 潮流を閉じる | `domain/tide-closure.{hpp,cpp}` (C-25), `application/tide-closure.{hpp,cpp}`, `src/adapters/http/api/tide-api.{hpp,cpp}` |
| use case | `application/flow-use-cases.{hpp,cpp}`, `application/project-overview.{hpp,cpp}` (画面の読み取りモデル) |
| 描画 | なし (C++ 版は Web UI を持たない。グラフは `GET /api/projects/:code/overview` の読み取りモデルとして返す。旧 Web UI は亜流ノード → `?variant=<id>` で詳細も同じ id から引いていた) |

テスト: `tests/evolution-streams/*.test.cpp`。

## 受け入れ契約

- C-25 planTideClosure(tide, draft, at): 潮流を閉じるときは理由・主体・出所・時刻を記録し、既に閉じた潮流の最初の記録を上書きしない (CF-TIDE-CLOSE-001)

## 未決

本流の物理命名は 2026-09-20 に `evolution/x/y/main` (`mainline: suffix-main`、作業接頭辞 `feature`) と
確定した。git は `evolution/x/y` とその配下を同時に持てず、亜流自身を本流にすると配下の名前空間を
恒久的に塞ぐため。値はプロジェクト設定のままで、未指定のときにこの既定が入る。
時間軸方向・色・折畳みは実装提案 (列=潮流、行=作成順、合流は上部の正式ルールへ)。
