# Conflux アーキテクチャ

## 採用観点

- 言語: C++20 (2026-12-13 に TypeScript 版から移植。TS 版は `33434b2` を最後に削除)。CMake 3.24+ でビルドし、
  ネイティブ実行ファイル `bin/conflux` として動く。HTTP/1.1 の待受と Cc への HTTP(S) 呼び出しは LUDIARS Portus
  (C++ 版、git submodule `lib/Portus`)、ビルドの堅牢化は Lorica (`lib/Lorica`)、JSON は nlohmann/json。
  TS の書き方と C++ の対応・ビルドの詳細は [cpp-conventions.md](cpp-conventions.md)。
- HTTP は JSON API・Cc フック・`/health` だけを提供する。Web UI は C++ 版には無い (下記「表示 adapter」)。
- 業務判断は純関数 (`src/<domain>/domain/*.{hpp,cpp}`)、I/O は adapter (`src/adapters/**`)、
  手順は use case (`src/<domain>/application/*.{hpp,cpp}`)。use case は port (純粋仮想クラス) だけに依存する。
- 時刻と ID は `Clock` / `IdGenerator` を注入する (テスト決定性)。
- 外部処理 (spawn / ビルド / デプロイ / Cc harness 選択) は `requested` / `succeeded` / `failed` /
  `unknown` / `not_connected` を区別する。`unknown` は照合なしに再送しない。
  `not_connected` は「送っていない」ことが確定している状態で、成功扱いしない。

## レイヤ依存

```
src/main.cpp (composition root)
  └ src/adapters/http   (router, request 解析, JSON 応答, Portus の待受 http-server)
       └ src/<domain>/application (use case)
            ├ src/<domain>/domain (純関数・型)
            └ src/<domain>/ports.hpp (port)
  └ src/adapters/storage, src/adapters/cc, src/adapters/deploy (port 実装。Cc は Portus の HTTP クライアント経由)
src/shared (Result, Clock, IdGenerator, RecordStore, JSON 変換, JS 互換の文字列・数値)
```

## 表示 adapter (Web / Tela)

TS 版にあった Web UI (`src/adapters/http/html/**` と HTML ページ・フォーム POST の経路) は C++ 版には移さず廃止した
(2026-12-13 方針: UI は不要。[web-ui.md](../feature/web-ui.md) の CF-WEB-001 は廃止)。C++ 版の HTTP は
JSON API・フック・health だけで、画面を持たない。
後続の Tela オーバーレイ UI は従来どおり、application の use case と読み取りモデル (`loadProjectOverview` 等) を
呼ぶ表示・入力 adapter として足す。画面状態 (選択 id・表示面・タブ・拡大率) は adapter の関心で、
業務ルール・履歴・権限判定は adapter に置かない (権限は use case が Cc 応答で判定)。
Tela adapter は Tela ホストの接続方式が決まってから `src/adapters/tela/**` (platform-foundation 所属) として追加する。

下層 (domain) は上層 (application / adapters) を import しない。ドメイン間参照は domain 型の
読み取りのみ許し、状態変更は各ドメインの use case を経由する。

## ドメインとディレクトリの所属

| ドメイン | src | tests | 仕様 |
|---|---|---|---|
| evolution-streams | `src/evolution-streams/**` | `tests/evolution-streams/**` | CF-FLOW-001, CF-GRAPH-001, CF-TIDE-CLOSE-001 |
| play-feedback | `src/play-feedback/**` | `tests/play-feedback/**` | CF-COMMENT-001, CF-DEBUG-001 |
| adoption-decisions | `src/adoption-decisions/**` | `tests/adoption-decisions/**` | CF-MERGE-001, CF-TOP-RATED-001 |
| cc-management-feed | `src/cc-management-feed/**`, `src/adapters/cc/cc-management-events-gateway.{hpp,cpp}` | `tests/cc-management-feed/**` | CF-MGMT-01 |
| project-workspaces | `src/project-workspaces/**` | `tests/project-workspaces/**` | CF-PROJECT-001 |
| implementation-requests | `src/implementation-requests/**` | `tests/implementation-requests/**` | CF-SPAWN-001 |
| playable-results | `src/playable-results/**` | `tests/playable-results/**` | CF-ARTIFACT-001, CF-BUILD-001, CF-DEPLOY-001 |
| flow-isolation | `src/flow-isolation/**` | `tests/flow-isolation/**` | CF-HARNESS-001 (Cf 側の選択と照合のみ) |
| platform-foundation | `src/shared/*`, `src/adapters/**`, `src/main.cpp`, `contracts/*`, `include/augur/*`, ビルド定義 (`CMakeLists.txt`, `cmake/*`, `lib/*` submodule), `tools/parity/*` | `tests/shared/*`, `tests/adapters/**`, `tests/support/*`, `tests/test-main.cpp` | CF-DESIGN-001, CF-OPS-001 (CF-WEB-001 は廃止) |

正本の membership は `spec/domains/<domain>.domain.json` (`spec/feature/autonomous-adoption.md` は adoption-decisions)。
`lib/**` (submodule の中身) と `tools/**` を除く追跡ファイルは、いずれか 1 つのドメインにだけ属する。

## 状態

全レコードを 1 つの JSON ドキュメント (`{ "version": 1, "collections": {...} }`、`conflux-state.json`) として保存する
(`src/adapters/storage/json-file-database.{hpp,cpp}`)。TS 版が書いた既存ファイルをそのまま読み、同じ形で書き戻す。
保存 adapter は一時ファイル書込み → rename で置き換え、読込時に `version` を照合する。
保存先は `CONFLUX_DATA_DIR` で必須指定 (未設定は起動時エラー)。成果物本体は保存しない。

## 不変条件 (全体)

- I-1 別プロジェクトの潮流・亜流・コメント・成果物を相互に参照しない (全 use case が projectCode を照合)。
- I-2 Cc 由来の事実 (conflux_flow、役職、統合完了、spawn 結果) は Cc/Rv/GitHub の応答でのみ更新する。
- I-3 外部処理の結果不明を成功として表示しない。
- I-4 Cf Flow 設定は Rv/GitHub ワークフロー設定を読み書きしない (Cf は参照値も保持しない)。
