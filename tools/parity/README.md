# Conflux parity harness

TS 版と C++ 版の Conflux を HTTP 越しのブラックボックスで比較するための道具。Node 22 以上、npm 依存なし。

TS 版は `33434b2` を最後にリポジトリから削除した。比較の基準 (TS 版) は、その commit を git worktree に
取り出して動かす (TS 版は実行時依存なし。Node 22.18 以上の型除去で `src/main.ts` を直接実行する)。

## 使い方

```sh
# 1. TS 版の基準を worktree に取り出す (初回だけ。リポジトリの隣に置く例)
git worktree add ../conflux-ts 33434b2

# 2. 実装ごとに 1 回ずつ実行 (fake Cc と本体を空きポート・新しいデータディレクトリで起動 → シナリオ → 停止)
#    コマンドは -- の後に書く。cwd はこのリポジトリのルート
node tools/parity/run.mjs ts  -- node ../conflux-ts/src/main.ts
node tools/parity/run.mjs cpp -- ./bin/conflux      # Windows は bin\conflux.exe

# 3. 正規化済み出力の比較 (差分があれば exit 1)
node tools/parity/diff.mjs ts cpp

# 後片付け (基準が要らなくなったら)
git worktree remove ../conflux-ts
```

- 既定では JSON API (`/api/**`)・フック・`/health`・共通のエラー経路 (404 / 誤メソッド / Host・Origin 拒否 / 不正 JSON / 1MB 超の本文) だけを比較する。
- Web UI (HTML ページ `/`, `/projects/:code`, `/projects/:code/top-rated` と `/projects/...` へのフォーム POST) は C++ 版に無い (CF-WEB-001 廃止) ので、`--with-ui` を付けたときだけ実行する (`run.mjs <label> --with-ui -- ...`。TS 版の UI を記録したいときだけ使う)。比較する 2 つの実行は同じフラグで揃えること。
- 決定性の確認: `run.mjs ts-a -- node ../conflux-ts/src/main.ts` と `ts-b` (C++ なら `cpp-a` / `cpp-b`) を実行して `diff.mjs ts-a ts-b` が `OK: no differences` になること。
- 1 回の実行は約 20 秒 (管理フィードの送信タイマー 10 秒を待って outbox が空になるまで待つため)。

## 構成

| ファイル | 役割 |
|---|---|
| `fake-cc.mjs` | 偽 Concordia。`/v1/project-codes`、harness select、spawn / spawn 照会、ビルド要求、本人照会、管理フィード。受けた要求を JSONL に記録。単体でも `node fake-cc.mjs --port N --log file` で起動できる |
| `scenario.mjs` | 決まった順序で HTTP を叩き、各往復 (method, path, 要求本文, status, content-type, Location, 応答本文) を記録 |
| `run.mjs` | 環境変数を組み立てて fake Cc と本体を起動、シナリオ実行、`out/<label>/` へ出力 |
| `normalize.mjs` | uuid 系 id → `tide_#1` など (初出順の連番)、実行中の ISO 時刻 → `<ts>`、実行中の epoch ms → `<epoch-ms>`、64 桁 hex → `<hex64#n>`、ポート → `<conflux-port>` / `<cc-port>` |
| `diff.mjs` | 往復ごとの差分 (JSON は構造比較、HTML/テキストは行差分)、Cc 要求、最終状態の差分 |

## 出力 (`tools/parity/out/<label>/`, git 管理外)

- `exchanges.json` / `cc-requests.json` (+ `cc-requests.jsonl`) / `state.json` (終了時の `conflux-state.json`): 生データ
- `normalized/{exchanges,cc-requests,state}.json`: 比較用。Cc 要求は順序どおりの `requests` と、10 秒タイマーで非同期に送られる `managementEvents` (集合として整列) に分けてある
- `coverage.json`: ルートごとのステータス集計、2xx/3xx を一度も返さなかったルート、シナリオの期待ステータスと違った往復
- `meta.json`, `service.log`

## fake Cc の決まりごと

- 登録プロジェクト: `PARITY` (conflux_flow=true)、`NOFLOW` (false)、`NOFIELD` (conflux_flow 欄なし)。それ以外は未登録
- spawn: 題名に `[reject]` → 422。作業名 `flaky-*` は初回 503 (照会では absent)、`ghost-*` は初回 500 だが起動済み (照会で found)
- ビルド: コミットが `baddad` で始まると 422 (失敗ビルドと再実行の確認用)
- 本人照会: `Bearer manager-token` → roles `[manager, member]`、`member-token` → `[member]`、その他 403、無し 401
- harness select: `session_id` が `reject-` で始まると 422
- 管理フィード: 初回 201 `{created:true}`、同じ event_key の再送は 200 `{created:false}`

## 正規化で吸収している非決定性

- id (`prefix_<uuid>`) と現在時刻 (startedAt, createdAt など、Cc へ送る `observed_at` の epoch ms 含む)
- 自動採否の `automation.fingerprint` (id を含む sha256)
- `ratingIds` / `artifactIds` / `playtestIds` は生成 id (uuid) 順に整列されるため、比較時は整列し直す
- 管理フィードの送信時刻と順序 (タイマー駆動)
- シナリオは各要求の後に 3ms 待ち、createdAt 等の同時刻による並び順の揺れを避けている。トップ評価の同点 (variantId 順) が起きないよう評価値もずらしてある
