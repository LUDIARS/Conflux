# Conflux (Cf)

CDGD (チャット・ドリブン・ゲーム・デベロップメント) のための流れワークスペース。
プロジェクトを開くと潮流 (tide)・亜流 (variant)・本流 (mainline) と分岐/合流をグラフで表示し、
コメント・ゲーム内デバッグからの評価・Cc への作業依頼・試遊成果物・合流 (正式ルール採否) を一か所で扱う。

- UX と価値 ID: [spec/ux/product.md](spec/ux/product.md)
- 構成と境界: [spec/architecture/overview.md](spec/architecture/overview.md), [spec/architecture/cc-integration.md](spec/architecture/cc-integration.md)
- ドメイン: [spec/domains/](spec/domains/) と [spec/feature/](spec/feature/)

## 実行 (Excubitor 管理)

C++20 のネイティブサービス (実行ファイル `bin/conflux`、Windows は `bin/conflux.exe`)。
サービスコード `conflux` として Excubitor が本体 checkout (`${ARS_ROOT}/Conflux`) で
`build_command` (Release・テスト無しの構成とビルド) を実行してから `bin/conflux` を起動する。
定義の正本は [excubitor.catalog.yaml](excubitor.catalog.yaml) (ポート・データ保存先・health URL・ビルド)。
worktree や手元からの直接起動はしない。運用の詳細は
[spec/architecture/service-operation.md](spec/architecture/service-operation.md) (CF-OPS-001)。

HTTP は JSON API (`/api/**`)・Cc フック (`/api/hooks/**`)・`/health` だけを提供する。
Web UI (HTML ページ) は C++ 版には無い (2026-12-13 方針。[spec/feature/web-ui.md](spec/feature/web-ui.md))。

| 環境変数 | 必須 | 意味 |
|---|---|---|
| `CONFLUX_DATA_DIR` | ✓ | 状態 JSON の保存先 (catalog では `${ARS_ROOT}/Conflux/data`、`.gitignore` 済み) |
| `CONFLUX_HOST` / `CONFLUX_PORT` | ✓ | 待受。loopback (`127.0.0.1` / `::1` / `localhost`) 以外は起動エラー。ポートの正本は catalog |
| `CONFLUX_CC_URL` | (✓) | Concordia の URL。未設定なら Excubitor が注入する `CONCORDIA_URL` を使う。どちらも無ければ起動エラー |
| `CONFLUX_CC_TIMEOUT_MS` | ✓ | Cc 呼び出しのタイムアウト |
| `CONFLUX_CC_SPAWN_PATH` / `CONFLUX_CC_SPAWN_LOOKUP_PATH` | | Cc の Cf spawn / 照会経路 (Cc 側未定義。未設定なら未接続) |
| `CONFLUX_CC_BUILD_PATH` | | Cc のビルド要求経路 (同上) |
| `CONFLUX_CC_IDENTITY_PATH` | | Cc の本人/役職照会経路 (未設定ならデプロイ不可) |
| `CONFLUX_MODE` | | 運用モード `solo` (ソロモード、個人プロダクト) / `org` (組織モード、API キー・トークン前提)。既定 `org`、それ以外の値は起動エラー。今は catalog で `solo` |
| `CONFLUX_HOOK_TOKEN` | | Cc フックの共有鍵 (32 文字以上。secret なので catalog に置かない)。未設定時、組織モードはフック受信を 503、ソロモードは loopback からのトークン無し要求だけ受けそれ以外は 503 |
| `LUDIARS_ALLOWED_HOSTS` | | Excubitor 共通の追加許可 Host (先頭ドットで親ドメインとサブドメイン) |
| `CONFLUX_VIEWER_ORIGINS` | | 追加で許可する Origin の完全一致リスト (既定は空) |

## ビルドとテスト

前提:

- CMake 3.24 以上
- C++20 コンパイラ (g++ 13 / clang / MSVC 2022)
- OpenSSL 3 の開発ファイル (Portus の HTTPS クライアントが使う。Debian/Ubuntu は `libssl-dev`)
- git submodule (`lib/Portus`: HTTP サーバ / クライアント、`lib/Lorica`: ビルドの堅牢化)。
  checkout 直後と submodule の版が変わった pull の後に `git submodule update --init --recursive`
- 初回の構成でヘッダのみの依存 (nlohmann/json、doctest) を sha256 固定で取得する。
  オフラインでは `-DCONFLUX_THIRDPARTY_DIR=<dir>` に同じヘッダを置く ([cmake/deps.cmake](cmake/deps.cmake))

```sh
git submodule update --init --recursive
cmake -S . -B build                      # Debug + テスト (CONFLUX_BUILD_TESTS=ON が既定)
cmake --build build --parallel 4         # bin/conflux と build/conflux_tests
ctest --test-dir build                   # doctest の全テスト (./build/conflux_tests を直接実行してもよい)

# Excubitor の build_command と同じ Release ビルド (テスト無し)
cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release -DCONFLUX_BUILD_TESTS=OFF
cmake --build build-release --config Release --parallel 4
```

警告を失敗にするときは `-DCONFLUX_WERROR=ON`。書き方の約束は
[spec/architecture/cpp-conventions.md](spec/architecture/cpp-conventions.md)。

## TS 版との parity 確認

C++ 版は TypeScript 版 (`33434b2` まで同梱、以降は削除) から移植した。HTTP の振る舞いが TS 版と
同じことは [tools/parity](tools/parity/README.md) で確かめる (Node 22 以上。TS 版は git worktree に
取り出して動かす)。

```sh
git worktree add ../conflux-ts 33434b2
node tools/parity/run.mjs ts  -- node ../conflux-ts/src/main.ts
node tools/parity/run.mjs cpp -- ./bin/conflux
node tools/parity/diff.mjs ts cpp        # 差分があれば exit 1
```
