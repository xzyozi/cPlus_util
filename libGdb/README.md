# libGdb エビデンス採取テストフレームワーク（sample）

GDB を使った C++ 単体検証で、エビデンス（証跡）を楽に採取するための作業用
ツール。テスト対象を実行し、GDB のネイティブ出力（`p 変数` の型付き表示）を
そのまま証跡として残すことを狙う。現状は **sample（お手本）** として扱う。

構成は `sclComBatTest` / `sclWebApiTest` と同じフラット形式に揃えている
（どちらもこのリポジトリには含まれない、業務側の既存テスト）。
`libGdb` は、これらのテストを作るときの雛形であり、`gdb_probe.hpp` の正本を持つ。

## 実行環境

- Linux + g++ + gdb + bash 4+（**PostgreSQL は不要**、業務ライブラリにも依存しない）
  - `run_tests.sh` は `declare -A` を使用するため bash 4+ が必要（macOS 標準の bash 3.2 では動かない）。

## ディレクトリ構成

```
libGdb/
├── README.md
├── main.cpp              # ドライバ（ケース名を受け取り1ケース実行。IN_* / RET= / VALUE= を出力）
├── sampleTarget.hpp      # 試験対象（sample: インメモリのデータストア）
├── sampleTarget.cpp
├── Makefile              # ビルド。出力は generated/
├── run_tests.sh          # ケース表を1ケースずつ別プロセスで実行し 良/否 を判定
├── make_summary.sh       # 1回の実行分の証跡をケースごとの一覧（summary.html）にまとめる
├── check_probe_version.sh # 正本とコピー先の gdb_probe.hpp の版ずれを比較
├── AGENTS.md             # エージェント向けの作業規則（短い規則＋手順書へのリンク）
├── cases/
│   └── sample.tsv        # ケース表（S01〜S05）
├── libGdb/               # ライブラリ本体（ヘッダのみ）
│   └── gdb_probe.hpp     # 共有資産の正本（version: 2）。各テストへコピーして使う
├── docs/
│   └── TEST_CREATION_GUIDE.md
└── generated/            # obj・実行ファイル・証跡・結果。管理外（make clean で削除）
```

構成のルールは [ライブラリ構成ルール](../docs/LIBRARY_STRUCTURE.md) に従う。
ヘッダのみのライブラリのため、`make lib`（`.a` の作成）はない。

- **`gdb_probe.hpp`（正本）**: 持ってきて基本変更しないものとして扱う。変更が必要な
  ときは、`libGdb/` の正本を直す。**`version` は動作に影響する変更のときだけ上げる**
  （コメントだけの変更では上げない）。履歴はヘッダ先頭のコメントに書く。
  コピー先とのずれは `./check_probe_version.sh <コピー先のパス>` で確認する
  （`0`=一致、`1`=差分あり、`2`=ファイルなし・引数不足。コメント・空行のみの差は区別して表示）。
  各テストは `libGdb` に依存せず、コピーしたファイルだけで独立して扱う。
- **ドライバ（`main.cpp`）**: 標準出力に `IN_*=`（入力）、`RET=`、`VALUE=` を出す。
  `run_tests.sh` はこの出力でケースの合否を判定し、証跡にも使う。
- **`generated/`**: `make` では消さない。`make clean` で削除する。証跡は
  `generated/evidence/<実行日時>/` に実行ごとに分かれて残る。

## 使い方

```bash
make                                    # generated/libGdbSample を作る
./run_tests.sh                          # cases/*.tsv を全件実行
./run_tests.sh --filter 'S0[1-3]'       # ID が glob に一致するケースのみ
./run_tests.sh --filter S01,S05         # カンマ区切りで複数指定（各要素は glob）
./run_tests.sh --gdb                    # gdb 経由で実行し、gdb_probe の入出力を証跡に保存
CASE_TIMEOUT=120 ./run_tests.sh         # 1ケースの時間の上限を 120 秒にする（既定 60、0 で無制限）
./make_summary.sh                       # 最新の実行分の一覧を作り直す（run_tests.sh が最後に自動で呼ぶ）
make clean                              # generated/ を削除（証跡も消える）
```

- `run_tests.sh` はサンプル（`main.cpp`）のテスト。`gdb_probe.hpp` 自体のモジュールテストは
  リポジトリ直下の `tests/libGdb/` にあり、ルートで `make -C tests libGdb` を実行する。
- 判定は `良` / `否` の2種類。`--gdb` 時は、観測点（`gdb_probe`）で1回も止まらなかったケースも `否` にする
  （`rbreak` が張れない、最適化で観測点が消えた等で、証跡が空のまま `良` にしないため）。
- 終了コード: 0=全件 良 / 1=否あり / 2=準備不備（実行ファイルなし、`--gdb` で gdb なし、
  `--filter` に一致するケースが0件、見つからないケース表あり 等）。
- 複数のケース表を指定した際、途中で見つからないケース表があっても stderr にエラーを出して
  残りのケース表を最後まで実行し、結果ファイルと `summary.html` を出力した後に終了コード `2` を返す。
- `generated/result_<日時>.tsv` に判定の一覧を保存する。列数が不正な行も `否` として記録する。
- ケース ID は、全ケース表を通して一意にする。同じ ID の行は実行せず `否`（`ID 重複`）にする
  （証跡 `<ID>.log` が上書きされて、先のケースの証跡が失われるため）。
- 1 ケースの実行には時間の上限がある（`CASE_TIMEOUT`、既定 60 秒、`0` で無制限）。超えたケースは `否`（`時間切れ`）にする。
- ドライバと gdb の標準入力は `/dev/null` に切り離す。ドライバが標準入力を読んでも、ケース表の続きの行を
  取り込んで後続のケースが飛ばされることはない。
- 同じ秒に 2 回実行したときは、2 回目の証跡ディレクトリと結果ファイルに `_02` のような連番が付く（前の実行の結果は消えない）。
- 証跡は `generated/evidence/<実行日時>/<ID>.log`。先頭付近に入力（`IN_*=`）、続いて
  `RET=`・`VALUE=` を記録する。`--gdb` 時は観測点ごとに GDB のネイティブ表示が入る。
- `run_tests.sh` 自体の回帰テストは `tests/libGdb/run_tests_regression.sh`（ドライバと gdb をスタブにするので g++・gdb は不要）。
  ルートで `make -C tests libGdb` を実行すると、`gdb_probe.hpp` のモジュールテストと一緒に動く。
- 対象ごとに変える値（実行ファイル名、ドライバへ渡す引数、時間の上限の既定値）は、`run_tests.sh` の先頭の
  「対象ごとに変える設定」にまとめてある。新しいテストを作るときは、そこだけを直す。

### 証跡の一覧（`summary.html`）

`run_tests.sh` は最後に `make_summary.sh` を呼び、`generated/evidence/<実行日時>/summary.html` を作る。
1ケース1行で、ID・判定・詳細・入力（`IN_*=`）・戻り値・出力値・GDB の観測点（`--gdb` 時）を並べる。
行の順番は結果ファイルと同じ。判定はしない（`run_tests.sh` の判定をそのまま載せる）。

- ブラウザで開いて表を選択し、単体試験成績書（Excel）へ貼り付ける。セル内の改行は、
  貼り付けても同じセルの中に収まる。
- GDB の観測点の列には、観測点ごとの `[GDB] === probe: <ラベル> ===` と `p value` の表示だけを載せる。
  `rbreak` の `Breakpoint N at ...` の行、`(gdb) p value` の行、終了時の `[Inferior 1 ...]` の行は載せない
  （ログ `<ID>.log` には残る）。
- 過去の実行分は `./make_summary.sh generated/evidence/<実行日時>` で作り直せる。
- **制約**: `summary.html` の観測点の列には、試験対象自身の標準出力が混ざることがある（ログ `<ID>.log` 上で GDB の表示と混在するため）。

### `--gdb` の出力例

ケース `one`（S01）の `generated/evidence/<実行日時>/S01.log`。Rocky Linux 8（gdb 8.2、g++ 8.5）で
採取した。`main.cpp` は、検索条件 `query` と検索結果 `out` を観測する。

```text
Breakpoint 1 at 0x401850: file libGdb/gdb_probe.hpp, line 43.
void gdb_probe<SampleTarget::Query>(char const*, SampleTarget::Query const&);
Breakpoint 2 at 0x40186f: file libGdb/gdb_probe.hpp, line 43.
void gdb_probe<std::vector<SampleTarget::Item, std::allocator<SampleTarget::Item> > >(char const*, std::vector<SampleTarget::Item, std::allocator<SampleTarget::Item> > const&);
IN_CASE=one
IN_QUERY=grp=1,code=A01

[GDB] === probe: query ===
(gdb) p value
$1 = (const SampleTarget::Query &) @0x7fffffffd5d0: {
  grp = 1,
  code = "A01"
}

[GDB] === probe: out_dump ===
(gdb) p value
$2 = std::vector of length 1, capacity 1 = {{
    id = 1,
    grp = 1,
    code = "A01\000\000\000\000",
    name = "one\000\000\000\000\000\000\000\000\000\000\000\000"
  }}
RET=NML
VALUE=count=1
[Inferior 1 (process 122323) exited normally]
```

- 先頭の `Breakpoint N at ...` と関数名の行は、`rbreak` が観測点（型ごとの実体）に
  ブレークポイントを張ったときの表示。型ごとに2行ずつ出る。
- `IN_*=`・`RET=`・`VALUE=` はドライバの出力で、GDB の表示と同じログに入る。
- 出力は `p value` の素の表示で、加工しない。構造体は参照の型とアドレス付き
  （`(const SampleTarget::Query &) @0x...`）で表示される。固定長 char 配列は末尾の `\000` まで表示される。
- 表示の細部（アドレス、参照の表示、プロセス番号）は gdb の版と環境によって異なる。

## ケース表の書き方（`cases/sample.tsv`）

タブ区切り・UTF-8・LF。`#` で始まる行はコメント。4列。

| 列          | 内容                                                             |
| ----------- | ---------------------------------------------------------------- |
| `id`        | ケース ID（`S01` など）                                          |
| `case`      | `main.cpp` のケース名（`one` `many` `mixed` `none` `invalid`）   |
| `exp_ret`   | `NML` / `ERR`                                                    |
| `exp_value` | ドライバの `VALUE=` の期待値（`count=<件数>`）。`-` は照合しない |

- 空文字は `<empty>` と書く（`case` と `exp_value` で使える）。タブ区切りの読み込みでは、
  連続したタブが1つにまとまり空の列が消えるため、列を空にしない。

## 観測点の仕組み（汎用マーカー `gdb_probe`）

観測点は libGdb 共通の**汎用テンプレートマーカー** `gdb_probe(label, value)`
に統一している（`libGdb/gdb_probe.hpp`）。見せたい変数を値として渡すだけで、
型は自動推論される。対象が変わってもマーカーは書き直さない。

```cpp
std::vector<Foo> out;
readSomething(key, out);
gdb_probe("out_dump", out);   // ここで停止。value=out を GDB が丸ごと表示
```

`run_tests.sh --gdb` が生成する `.gdb`（`generated/probe.gdb`）は**対象非依存の汎用形**で、
メンバ名を列挙しない。

```gdb
rbreak ^gdb_probe
commands
  silent
  printf "\n[GDB] === probe: %s ===\n", label
  printf "(gdb) p value\n"
  p value
  continue
end
run
```

`gdb_probe` はテンプレートなので、実体はマングル名
`gdb_probe<T>(char const*, T const&)` になる。プレーン名の
`break gdb_probe` では張れないため、正規表現で全インスタンスに張れる
`rbreak ^gdb_probe` を使う。`__attribute__((noinline))` と `-O0` により、
観測点が最適化で消えないようにしている。

`rbreak ^gdb_probe` は、名前が `gdb_probe` で始まる関数すべてに止まり、`label` を表示しようとする。
テスト側で `gdb_probe` で始まる名前の関数（例: `gdb_probe_init`）を作らないこと。

### ビルドは `-O0` で行う（`-O2` の扱い）

観測点を確実に使うには、`-g3 -O0` でビルドする。

- **`gdb_probe.hpp` の version 1:** `-O2` でビルドすると、実行ファイルから `gdb_probe`
  の関数が消える（実機の gdb 8.2・g++ 8.5 で、`nm` に `gdb_probe` が出ないことを確認した）。
  このとき `rbreak ^gdb_probe` は一致する関数を見つけられず、`probe.gdb` が
  `Argument required (one or more breakpoint numbers)` のエラーで止まり、プログラムは実行されない。
  `run_tests.sh` では `RET=` が出ないため `否` になる（`良` にはならない）。
  原因は、`volatile` の位置の誤り（`volatile const char *l` は変数自体が `volatile` ではない）。
  CI（g++ と gdb 17.1、Ubuntu）では、この誤った形だと `-O2` で `gdb_probe` の関数が消え、直した形だと残ることを
  `probe_build_check.sh` の「参考」の出力で確認した。
- **version 2:** `volatile` を変数自体に付けた（`const char *volatile l`）。CI（g++ と gdb 17.1、Ubuntu）では、
  `-O2` でも `gdb_probe` の関数が残り、gdb が止まって値を表示できることを `tests/libGdb/probe_build_check.sh` で確認している。
  **実機（gdb 8.2・g++ 8.5）では未確認**。実機で `-O2` を使う前に、`nm` で `gdb_probe` が出ることと、
  `run_tests.sh --gdb` が `良` になることを確かめる。確認できるまでは、`-O0` でビルドする。

### ラベルに `nullptr` を渡したとき

ラベルを `nullptr` にしても、観測点は止まらずに次へ進む。GDB の表示は
`[GDB] === probe: (null) ===` になる（実機の gdb 8.2 で確認）。

## 新しいテストを作るとき

詳細は [テストコード作成手順](docs/TEST_CREATION_GUIDE.md) と、エージェント向け規則 [AGENTS.md](AGENTS.md) を参照。

1. 新しいディレクトリ（例: `sclXxxTest/`）を `libGdb` と同じ階層に作る。
2. `libGdb/gdb_probe.hpp` を `<新しいディレクトリ>/libGdb/gdb_probe.hpp` へコピーし、リポジトリルートから `./libGdb/check_probe_version.sh <コピー先のパス>`（新しいディレクトリからなら `../libGdb/check_probe_version.sh`）で正本との一致を確認する。
3. `main.cpp`（ドライバ）、`Makefile`、`run_tests.sh`、`make_summary.sh`、`cases/*.tsv` を、この sample
   または `sclComBatTest` を雛形に用意する。実ライブラリにリンクするテストは、
   `sclComBatTest/Makefile` を雛形にする。`make_summary.sh` はログの形式だけに依存するので、
   そのままコピーして使える（HTML タイトルの固定表記もそのまま維持してよい）。
4. コピーした `run_tests.sh` と `make_summary.sh` には実行権限を保つ（`cp -p` または `chmod +x`）。

## 補足

- 本 sample は業務ライブラリに依存せず、`USE_LIBS` による切替は廃止した。
- `generated/` は版管理の対象外（ルートの `.gitignore` で除外）。
- ビルド・実行（実 GDB）は Linux 実機（g++ + gdb）に依存する。
