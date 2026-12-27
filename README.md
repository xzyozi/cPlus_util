# cPlus_util

C++ の小さなユーティリティライブラリ集。各ライブラリは標準ライブラリだけに依存し、
リポジトリ直下の `libXxx/` ディレクトリごとに独立してビルドできる。

## ライブラリ一覧

| ライブラリ                   | 内容                                         | C++ 標準 | `.a` |
| ---------------------------- | -------------------------------------------- | -------- | ---- |
| [libArgs](libArgs/README.md) | コマンドライン引数解析                       | C++17    | あり |
| [libConf](libConf/README.md) | `key=value` 形式の設定ファイル管理と再読込   | C++11    | あり |
| [libGdb](libGdb/README.md)   | GDB を使った単体検証の証跡採取（ヘッダのみ） | C++11    | なし |
| [libMenu](libMenu/README.md) | 番号入力の CUI 階層メニュー                  | C++17    | あり |
| [libTemplate](libTemplate/README.md) | 新規 `libXxx` 作成用の動く雛形（`AGENTS.md` 同梱） | C++17 | あり |
| [libTokenizer](libTokenizer/README.md) | 空白区切り文字列の分割・UTF-8 検査・型振り分け | C++17 | あり |

## 構成ルール

ディレクトリ構成、Makefile のターゲット、生成物の置き場所、利用側への取り込み方法は
[ライブラリ構成ルール](docs/LIBRARY_STRUCTURE.md) にまとめている。

## 取得

モジュールテストが使う doctest を submodule で管理しているため、submodule も一緒に取得する。

```bash
git clone --recurse-submodules https://github.com/xzyozi/cPlus_util.git
git submodule update --init   # submodule なしで clone した場合
```

## ビルドとテスト

```bash
make -C libArgs           # generated/libArgs.a と generated/libArgsSample を作る
make -C libArgs lib       # generated/libArgs.a だけを作る
bash libArgs/run_tests.sh # サンプルのテスト（run_tests.sh があるライブラリのみ）
make -C libArgs clean     # generated/ を削除
make -C tests             # モジュールテスト（doctest）を全ライブラリ分作って実行する
make -C tests libArgs     # libArgs のモジュールテストだけを実行する
bash .github/ci.sh        # CI と同じ手順で lib*/ を順にビルド・テストし、最後に tests/ を実行する
```

テストは2種類ある。

- **モジュールテスト**（`tests/libXxx/`）: ライブラリ本体の公開 API を検査する。全ライブラリにある。
  `libXxx/` を持ち出したときに付いてこないよう、ライブラリのディレクトリには置かない。
- **サンプルのテスト**（`libXxx/run_tests.sh`）: サンプル（`main.cpp`）の仕様をケース表で確認し、
  証跡を残す。libArgs と libGdb にある。

詳細は [ライブラリ構成ルール](docs/LIBRARY_STRUCTURE.md) の5章を参照。

実行環境は Linux（g++ + GNU make + bash 4+）。libGdb の `--gdb` テストには gdb が必要。
CI（GitHub Actions）では `push` / `pull_request` でビルド・テストに加え、`shellcheck` と失敗時証跡の Artifact 保存も実行する。
