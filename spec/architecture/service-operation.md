# Conflux のサービス運用 (CF-OPS-001)

Conflux を Excubitor (Ex) 管理のサービスとして起動できる状態にするための約束事。
起動・停止・再起動の実施そのものはこの仕様の範囲外で、`cc-test` の claim/release と
Ex HTTP control を使って、別途許可を得たうえで行う。

## 起動定義

- 正本はサービス所有の `excubitor.catalog.yaml` (code `conflux`、project_code `Cf`)。
- `cwd: ${ARS_ROOT}/Conflux` (本体 checkout)、`command: bin/conflux` (C++ 版のネイティブ実行ファイル。
  Windows では Ex が PATHEXT で `bin/conflux.exe` に解決し、cmd.exe を挟まず直接起動する)。
- `runtime: node` は「Node で動かす」意味ではない。Ex にネイティブ常駐サービス用の runtime が無いため、
  `command` の先頭語を cwd → PATH の順で実行ファイルへ解決してそのまま spawn する「コマンド起動 runtime」
  (node / python) を借りている。ネイティブ用の runtime が Ex に入ったらそちらへ移す。`NODE_ENV` は設定しない。
- ビルド: `build_command` に `cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release -DCONFLUX_BUILD_TESTS=OFF
  && cmake --build build-release --config Release --parallel 4` を置く。Ex は手動 start / restart・自動再起動の前と
  update 適用 (git ff の後) にこれを shell 経由で実行し、失敗したら起動しない。開発用の `build/` (Debug + テスト)
  とは別のディレクトリを使う。ビルドの前提 (CMake 3.24+、C++20 コンパイラ、OpenSSL 3 の開発ファイル) は
  [README](../../README.md#ビルドとテスト)。
- submodule (`lib/Portus`, `lib/Lorica`): checkout 直後は `git submodule update --init --recursive` が要る。
  Ex の update 適用は ff の後に `git submodule sync --recursive` → `git submodule update --init --recursive`
  を実行するが、start / restart 前のビルドは submodule を揃えない。手で pull した場合は submodule を更新してから起動する。
- `autostart: false`、`restart_policy: "no"`。起動は人が Ex から明示的に行う。
- ポート `4350`。2026-09-18 に `GET /api/v1/services` で既存サービスの port・health URL に
  4350 が無いことを確認して選んだ (4340 は既存サービスが使用中)。ポート番号は catalog にだけ書き、
  コードや README には固定値を持たない (port-source-rule)。
- 永続データは `CONFLUX_DATA_DIR=${ARS_ROOT}/Conflux/data`。`data/` は `.gitignore` 済み。
- ログは `${ARS_ROOT}/logs/conflux`。
- `frontend_url` は持たない。C++ 版は Web UI を提供しない (JSON API・フック・`/health` だけ。CF-WEB-001 は廃止)。
- `repo: LUDIARS/Conflux`。Ex が所有 catalog を読むには LUDIARS origin か `EXCUBITOR_TRUSTED_FRAGMENT_REPOS` への登録が要る。
- worktree・複製フォルダからは起動しない。

## Concordia への接続

- Cc の URL は Conflux の catalog に書かない。Concordia 所有 catalog の `provides: CONCORDIA_URL`
  を Ex が topology env として全サービスに注入するので、それを使う。
- `resolveCcBaseUrl` の優先順位: `CONFLUX_CC_URL` (明示値) → `CONCORDIA_URL` (Ex 注入)。
  どちらも無い、または http(s) でない場合は起動時に `ConfigError` で停止する。
- Cc 側で未定義の経路 (`CONFLUX_CC_SPAWN_PATH` ほか) は catalog に設定しない。未設定の機能は
  従来どおり「未接続」を返し、経路を推測しない。
- `CONFLUX_HOOK_TOKEN` は secret なので catalog に置かない。`CONFLUX_MODE` (`solo` | `org`、既定 `org`) は catalog で `solo` (ソロモード) にしている。トークン未設定の間、ソロモードのフック口は loopback からのトークン無し要求だけを受け、それ以外は 503。組織モード (`org`) ではトークン未設定ならフック口は 503 なので、切り替えるときは `CONFLUX_HOOK_TOKEN` を Vault に置く。

## Web 入口の制限

`web-bootstrap` の方針に合わせる。公開トンネル・Ex Viewer・`*_PUBLIC_URL` は設定しない。

- 待受は loopback に限る。`CONFLUX_HOST` が `127.0.0.1` / `::1` / `localhost` 以外なら起動エラー。
- Host: 自身の `127.0.0.1:<port>` / `localhost:<port>` / `[::1]:<port>` と、Ex 共通の
  `LUDIARS_ALLOWED_HOSTS` (カンマ区切り、trim・小文字化、先頭ドットは親ドメインとサブドメイン) だけを許可する。
  `.example.test` は `badexample.test` や `example.test.evil.test` に一致しない。
  URL・userinfo・パス・`*` を含む値は起動エラーにする (許可を広げない)。
- Origin: 送られてきた場合は完全一致の集合に含まれる必要がある。集合は自身の loopback origin と
  `CONFLUX_VIEWER_ORIGINS` (完全一致の http(s) origin) だけ。Host のドメイン許可を Origin 許可へ広げない。
  Origin の無い要求 (Ex health、Cc フック等のサーバ間呼び出し) は Host 検査だけを受ける。
- 検査は Portus の待受 (`src/adapters/http/http-server.{hpp,cpp}`) で本文の読み込みとルーティングの前に行い、拒否は 403
  (`host_not_allowed` / `origin_not_allowed`)。

## health

- `GET /health` は Ex の health check 用。応答 `status: "alive"` は「プロセスが HTTP を返せる」ことだけを示す。
- Cc への到達性は調べず `cc.reachability: "not_checked"` と返す。生存と Cc 接続を混同しない。
- `capabilities` は各外部機能の経路が設定済みかどうか (`configured` / `not_connected`) を返す。
  デプロイは実行手段が未確定 (CF-DEPLOY-001) なので常に `not_connected`。
- Cc の URL や共有鍵は応答に含めない。

## 受入条件

- C-16 resolveCcBaseUrl(env): CONFLUX_CC_URL の明示値を優先し、無ければ Excubitor が注入する CONCORDIA_URL を使い、どちらも無ければ起動を失敗させる
- C-17 admitWebRequest(headers, access): 許可外の Host、または完全一致集合に無い Origin の要求を 403 で拒否し、許可された要求は拒否しない
- C-18 describeHealth(config, startedAt): health は生存だけを示し、Cc 到達性を未確認とし、未設定の Cc 経路・デプロイを未接続として返す

述語は `contracts/{resolve-cc-base-url,admit-web-request,describe-health}.contract.hpp`。テストは
`tests/adapters/service-operation.test.cpp` (実ソケットでの検査は `tests/adapters/http-server.test.cpp`)。

## 未確認

- Ex 経由での実起動、health の実応答、Ex の `required_env` 検査と `${ARS_ROOT}` 展開の実挙動は未確認
  (本体 checkout への反映と起動許可が前提)。
- Ex Viewer から開く場合は、Viewer の Origin を `CONFLUX_VIEWER_ORIGINS` に、Viewer の Host を
  `LUDIARS_ALLOWED_HOSTS` に入れる必要がある。今回は Viewer を有効にしていない。
- C++ 版 (`bin/conflux`) の Ex 経由の実起動 (`build_command` の実行、Windows での `bin/conflux.exe` 解決を含む) は未確認。
