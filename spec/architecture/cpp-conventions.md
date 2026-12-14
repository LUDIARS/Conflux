# C++ 実装規約 (CF-DESIGN-001 補足)

Conflux は TypeScript から C++20 へ移植した。層構成・ドメイン境界・不変条件は
[overview.md](overview.md) のまま変えない。この文書は TS の書き方を C++ でどう表すかの正本。
TS 版は `33434b2` を最後にリポジトリから削除した。TS 版との HTTP の一致は [tools/parity](../../tools/parity/README.md)
で、その commit の git worktree を基準に確かめる。

## ビルド

- CMake 3.24+ / C++20。`git submodule update --init` の後
  `cmake -S . -B build && cmake --build build && ctest --test-dir build`。実行ファイルは `bin/conflux`。
- LUDIARS のライブラリはサービスで必要な分だけ使う (2026-12-13 方針)。git submodule で取り込む
  ([cmake/ludiars.cmake](../../cmake/ludiars.cmake)):
  - **Portus** (`lib/Portus/cpp`、`portus::portus`): HTTP/1.1 サーバ (待受) と Cc 呼び出しの HTTP(S) クライアント
    (`portus::fetch`)。OpenSSL 3.x の開発ファイルが要る。業務の経路表・要求解析は Conflux 自身の
    transport 中立な router が持ち、Portus は受け渡しだけをする (TS 版の 404/405・クエリ解釈を保つため)。
  - クエリは経路ごとの宣言制 (2026-12-14 方針。Portus に生の要求行を足す代わりの安全側の設計):
    `Router::add(method, pattern, handler, queryKeys)` で宣言した名前だけがハンドラに届く (いま宣言があるのは
    `GET .../variants/top-rated` の `limit`・`min_score` と `GET .../overview` の `variant` だけ)。宣言した名前が
    2 回以上来たら推測せず 400 `bad_request` (`duplicate query parameter: <名前>`)。Portus はボディを
    クエリと同じオブジェクトに混ぜるので、POST / PUT / PATCH / DELETE ではクエリを一切使わない。
    Portus 経由では同名の繰り返しは Conflux に届く前に後勝ちで 1 つにまとめられる (重複検査は transport 中立の
    Router の層で効く)。
  - **Lorica** (`lib/Lorica`): `lorica_harden_target` で全ターゲットを堅牢化する。
  - Portus は main に追従する (`.gitmodules` の `branch = main`。`git submodule update --remote lib/Portus` で上げる。
    2026-12-14 方針で固定を外した)。main の `a3cf046` まで `src/log/sink.cpp` の Augur の include が
    `#ifdef _WIN32` の内側にあり Linux でビルドできないので、その形のままのときだけ
    [cmake/ludiars.cmake](../../cmake/ludiars.cmake) がこの 1 ファイルに 2 つのヘッダを強制 include する
    (上流 PR #6 が入れば自動で効かなくなる)。
  - Windows では Portus も OpenSSL が必須 (2026-12-14 方針: OpenSSL なしの Windows 対応はしない)。
- サードパーティはヘッダのみの 2 つを sha256 固定で取得する ([cmake/deps.cmake](../../cmake/deps.cmake)):
  nlohmann/json 3.12.0 (状態文書と API の JSON、型付きの変換)、doctest 2.4.12 (テストのみ)。
  オフラインでは `-DCONFLUX_THIRDPARTY_DIR=<dir>` に同じ 2 ファイルを置く。
- `src/**/*.cpp` (main.cpp を除く) は自動で `conflux_core` ライブラリに入り、`tests/**/*.cpp` は
  `conflux_tests` に入る。ファイルを足しても CMakeLists.txt の編集は要らない (再 configure は要る)。
- Windows (MSVC, `/utf-8`) と Linux (g++ 13 / clang) の両方で通すこと。POSIX 専用 API を直接使わない。

## 移植しないもの

- Web UI (`src/adapters/http/html/**`、HTML ページとフォーム POST の経路、CF-WEB-001) は C++ 版に移さない
  (2026-12-13 方針: UI は不要)。HTTP は JSON API・フック・health だけを提供する。

## ファイルと名前

- ファイルは TS と同じ場所・同じ kebab-case 名で `.hpp` (宣言・型・小さな inline) と `.cpp` (実装) に分ける。
  例: `src/evolution-streams/domain/flow-rules.ts` → `flow-rules.hpp` + `flow-rules.cpp`。
  型だけのファイル (model.ts, ports.ts) は `.hpp` のみでよい。
- include はプロジェクトルート `src/` 起点: `#include "evolution-streams/domain/model.hpp"`。
- 名前空間はドメインごと: `conflux::evolution_streams`, `conflux::play_feedback`,
  `conflux::adoption_decisions`, `conflux::project_workspaces`, `conflux::implementation_requests`,
  `conflux::playable_results`, `conflux::flow_isolation`, `conflux::cc_management_feed`,
  adapter は `conflux::adapters` (配下で `conflux::adapters::http` / `::cc` / `::config` / `::html` も可)。
  共有カーネルは `conflux`。
- 識別子は TS と同じ綴りを保つ (追跡性のため): 型は PascalCase、関数・メンバは camelCase
  (`planVariant`, `projectCode`)。Augur 契約の `symbol` もこの名前で引く。定数は TS どおり UPPER_SNAKE。

## 型の対応

| TS | C++ |
|---|---|
| `interface X { readonly a: string; readonly b?: number }` | `struct X { std::string a; std::optional<double> b; };` (readonly は付けない、値型) |
| 文字列リテラルの union `'a' \| 'b'` | `enum class` + `CONFLUX_ENUM_STRINGS` (shared/json.hpp)。JSON は元の綴り。`toString(e)` / `parseEnum<E>(s)` |
| 判別 union (`kind` / `state` / `status` で分岐) | `std::variant<A, B, ...>` (各選択肢は struct)。JSON は判別キー付きの元の形 |
| `readonly T[]` | `std::vector<T>` |
| `Record<string, T>` | `std::map<std::string, T>` |
| `number` | 件数・連番・バイト数など整数の意味のもの: `std::int64_t` / `int`。それ以外 (評価値・比率): `double` を `jsonNumber()` で書く |
| `string \| undefined` 引数 | `std::optional<std::string>` |
| `Result<T>` | `conflux::Result<T>` (shared/result.hpp)。`return fail("code", "msg");` / `return value;`。値なしは `Result<Unit>` |
| `ExternalOutcome<T>` | `conflux::ExternalOutcome<T>` = `std::variant<Accepted<T>, Rejected, NotConnected, UnknownOutcome>`。`{accepted: true}` は `AcceptedTrue` |
| `Clock` / `IdGenerator` | `conflux::Clock&` / `conflux::IdGenerator&` (shared/runtime.hpp)。時刻は ISO 文字列のまま |
| `RecordStore<T>` | `std::shared_ptr<conflux::RecordStore<T>>` (shared/record-store.hpp)。返り値はコピー |
| `serialByKey(scope, key, fn)` | 各ストア/用途ごとの `conflux::KeyedSerializer` (shared/serial-by-key.hpp) の `run(key, fn)` |
| port (interface) | 純粋仮想クラス (`virtual ~X() = default;`)。`Promise<T>` は外して同期の戻り値 `T` |
| `Promise` / `async` | 同期呼び出しにする。HTTP サーバはスレッドプールで要求ごとに並行し、共有状態は Database の mutex と KeyedSerializer が守る |
| throw (想定外のみ) | `std::runtime_error` / `std::logic_error`。想定内の拒否は必ず `Result` で返す |

## JSON

- `conflux::Json` = `nlohmann::ordered_json`。各レコード型と値型に ADL の
  `void to_json(Json&, const T&)` / `void from_json(const Json&, T&)` を同じ名前空間に書く。
  キー名・順序・省略の仕方は TS の型宣言どおりにする。既存の `data/conflux-state.json` (TS 版が書いたもの)
  をそのまま読めて、書き戻しても同じ形になることが要件。
- optional は「無ければキー自体を書かない」(`putOpt`)、読むときは欠落と null を無しとみなす (`getOpt`)。
  必須キーは `getReq` (欠落は例外)。
- 小数になりうる数値は `jsonNumber()` で書き、`4` が `4.0` にならないようにする。
- API 応答の JSON も同じ `to_json` を使う (TS の `JSON.stringify(record)` と同じ形)。
- `to_json` のキー順は TS の生成リテラルの順。TS が保存済みレコードをスプレッドで更新する型
  (`{ ...build, failureSummary }` で後から付くキーは末尾に来る) は `JsKeyOrder keyOrder{}`
  (shared/js-key-order.hpp) を持ち、`from_json` で保存時の順を覚えて `to_json` で「覚えた順 → 新しいキー」に並べ直す。

## JS 互換の部品

- TS が暗黙に頼っていた JavaScript の文字列・数値の意味は 1 か所にだけ書く。
  - `shared/text.hpp`: UTF-16 長・`String#trim`・`/\s/`・UTF-16 順の比較・UTF-8 の符号位置の読み書き
    (`nextCodePoint` / `appendUtf8`)。domain・adapter・契約述語の共用。
  - `shared/js-number.hpp`: `String(n)`・`Number(text)`・`Math.round`・`Number.isInteger` など。
  - `adapters/js-semantics.hpp`: 境界でだけ要るもの (`TextDecoder` 相当の UTF-8 置換復号、
    `encode/decodeURIComponent`、ASCII の小文字化)。domain からは使わない。

## テスト

- doctest。TS の `tests/<domain>/<name>.test.ts` は `tests/<domain>/<name>.test.cpp` に 1 対 1 で移す。
  `describe`/`it` は `TEST_SUITE`/`TEST_CASE` に、`assert.equal`/`deepEqual` は `CHECK`/`REQUIRE` に。
  テストの意図 (何を検証するか) と名前 (文言) は変えない。テストを減らさない。
- 共通の偽物・種データは `tests/support/fixtures.hpp|cpp`, `tests/support/seed.hpp|cpp`。
- doctest の main は `tests/test-main.cpp` だけが持つ。
