---
title: "ライブラリ構成ルール"
document_type: "development_standard"
document_role: "normative"
ssot_scope: "library_layout"
status: "draft"
version: "1.3"
created_at: "2026-12-03"
updated_at: "2026-12-27"
author: "Kiro"
owner: "cPlus_util 管理者"
purpose: "リポジトリ直下の各ライブラリのディレクトリ構成、ビルド、生成物、取り込み方法を統一する"
related_documents:
  - "ルート README（相対パス: ../README.md）"
  - "CI の入口（相対パス: ../.github/ci.sh）"
---

# ライブラリ構成ルール

このリポジトリに置く C++ ライブラリの、ディレクトリ構成・ビルド・生成物・取り込み方法の
ルールを定める。新しいライブラリを追加するとき、既存のライブラリを変更するときは、この
ルールに従う。

## 1. 基本方針

- ソースコードを正本とする。ビルド済みのライブラリ（`.a`）はコミットしない。
- 1ライブラリ = リポジトリ直下の1ディレクトリとし、ディレクトリ名は `libXxx` とする
  （`lib` + 先頭大文字の名前。例: `libArgs`、`libConf`）。
- 生成物は `libXxx/generated/`（モジュールテストは `tests/generated/`）だけに出力する。
  それ以外の場所に生成物を置かない。
- モジュールテストはライブラリのディレクトリに置かず、リポジトリ直下の `tests/` に置く（5章）。
  `libXxx/` を持ち出したときに、テストが付いてこないようにするため。
- テキストファイルは UTF-8（BOM なし）・LF 改行で保存する。

## 2. ディレクトリ構成

```text
libXxx/
├── README.md        # 必須。4章の項目を書く
├── Makefile         # 必須。3章のターゲットを持つ
├── libXxx/          # 必須。ライブラリ本体（公開ヘッダと実装）。利用側へ渡すのはここだけ
│   ├── xxx.hpp
│   └── xxx.cpp
├── main.cpp         # 必須。手で動かす確認用のサンプル（ケース表テストのドライバを兼ねてよい）
├── run_tests.sh     # 任意。サンプルのテスト（5.2）。ケース表で自動判定する場合に置く
├── cases/*.tsv      # run_tests.sh を置く場合は必須。ケース表
├── docs/            # 任意。README に収まらない手順書
├── (サンプル専用のファイル)  # 任意。例: sampleTarget.hpp/.cpp、config/
└── generated/       # 生成物（obj・.a・実行ファイル・証跡・結果）。Git の管理外
```

- ライブラリ本体は `libXxx/libXxx/` に置く。ライブラリ名のディレクトリを1段挟むことで、
  利用側の include が `#include "libXxx/xxx.hpp"` になり、ヘッダ名の衝突を避けられる。
- `libXxx/libXxx/` には、サンプル・テスト専用のコードを置かない。
- サンプル専用のファイル（試験対象のモック、デモが読む設定ファイルなど）は `libXxx/` 直下に置く。
- ヘッダは `.hpp`、実装は `.cpp` とする。

## 3. Makefile

### 3.1 ターゲット

| ターゲット    | 内容                                                                          |
| ------------- | ----------------------------------------------------------------------------- |
| `all`（既定） | `generated/libXxx.a` を作り、それをリンクして `generated/libXxxSample` を作る |
| `lib`         | `generated/libXxx.a` だけを作る                                               |
| `clean`       | `generated/` を削除する（証跡も消える）                                       |

- ヘッダのみのライブラリ（例: `libGdb`）は `.a` を作らないため、`lib` ターゲットを持たない。
  `all` はサンプルだけを作る。
- サンプルは `libXxx/*.cpp` を直接リンクせず、`.a` をリンクする。これにより、CI の `make` で
  `.a` の作成とリンクも検証される。

### 3.2 出力先

| 生成物       | パス                                                 |
| ------------ | ---------------------------------------------------- |
| オブジェクト | `generated/obj/`                                     |
| ライブラリ   | `generated/libXxx.a`                                 |
| 実行ファイル | `generated/libXxxSample`                             |
| 証跡・結果   | `generated/evidence/`、`generated/result_<日時>.tsv` |

### 3.3 コンパイルオプション

- 必ず `-Wall -Wextra -Wconversion` を付ける。
- `-std=` は、そのライブラリの対応標準（README に書くもの）を指定する。
- include パスは `-I .` だけにし、ソースは `#include "libXxx/xxx.hpp"` と書く。
  ライブラリ本体の中で同じディレクトリのヘッダを読む場合は `#include "xxx.hpp"` でよい。
- 依存するヘッダ（`libXxx/*.hpp` など）をオブジェクトの依存に入れ、ヘッダの変更で再ビルドされるようにする。

### 3.4 雛形

`libTemplate/Makefile` を雛形にする。ヘッダのみのライブラリは `libGdb/Makefile` を雛形にする。

## 4. README

各ライブラリの README には、次の項目を書く。

| 項目                   | 内容                                                           |
| ---------------------- | -------------------------------------------------------------- |
| 概要                   | 何をするライブラリか                                           |
| 実行環境               | OS、コンパイラ、**対応する C++ 標準**、外部依存の有無          |
| ディレクトリ構成       | 2章の構成に沿った一覧                                          |
| 使い方                 | `make`、`make lib`、サンプルの実行、テストの実行、`make clean` |
| プログラムからの使い方 | include の書き方、リンク方法、コード例                         |
| 制約                   | 対応しないこと、スレッド安全性など                             |

## 5. テスト

テストは目的の異なる2種類がある。

| 種類                    | 置き場所                               | 対象                                         | 目的                                                     |
| ----------------------- | -------------------------------------- | -------------------------------------------- | -------------------------------------------------------- |
| モジュールテスト（5.1） | `tests/libXxx/`                        | ライブラリ本体（`libXxx/libXxx/`）の公開 API | ライブラリの動作を保証する。全ライブラリに置く           |
| サンプルのテスト（5.2） | `libXxx/run_tests.sh`、`libXxx/cases/` | サンプル（`libXxx/main.cpp`）                | サンプルの仕様どおりに動くかを、ケース表と証跡で確認する |

サンプルのテストはサンプルに付属するものなので、ライブラリのディレクトリに置いてよい。
ライブラリ本体の動作の保証は、モジュールテストで行う。

CI（`.github/ci.sh`）は、直下の `Makefile` を持つ `lib*/` ディレクトリを順に処理し、`make` の後に
`run_tests.sh` があれば実行した上で、最後に `tests/` を実行する。
GitHub Actions の `ci.yml` では `shellcheck -S warning` によるシェルスクリプト検査と、失敗時証跡の
Artifact 保存（`if: failure()`）も行う。

### 5.1 モジュールテスト（tests/）

ライブラリの公開 API を、C++ のテストコードで検査する。テストフレームワークは doctest を使う。

```text
tests/
├── Makefile                 # make で全テストを作って実行する。make libXxx で1ライブラリだけ
├── doctest_main.cpp         # doctest の main（全テスト共通）
├── third_party/doctest/     # doctest（git submodule。版はタグのコミットに固定する）
├── libXxx/*_test.cpp        # ライブラリごとのテスト
└── generated/               # obj・テストの実行ファイル。Git の管理外
```

- テストは `make -C ../libXxx lib` で作った `libXxx.a` をリンクして作る。ライブラリの
  ソースを直接コンパイルしない。ヘッダのみのライブラリは `-I` の指定だけで作る。
- `-std=` は、テスト対象のライブラリの対応標準に合わせる。
- doctest は `-isystem` で読み込み、doctest 自身の警告を出さない。
- ライブラリを追加するときは、`tests/Makefile` の `TEST_LIBS` にライブラリ名を足し、
  `$(eval $(call LIB_TEST,<名前>,<-std の値>,<yes: .a あり / no: ヘッダのみ>))` を1行足す。
- ファイルやカレントディレクトリを使うライブラリ（libConf など）は、テストごとに一時ディレクトリへ
  移動して実行し、終わったら元に戻して削除する。リポジトリの中にファイルを作らない。
- 既存の動作を固定するテストを先に書いてから、不具合を直す。既知の不具合は、期待する動作で
  書いたテストに `doctest::should_fail()` を付け、Issue 番号をコメントに書く。不具合を直すと
  そのテストが失敗として報告されるので、そのときに `should_fail()` を外す。
- 実行ファイルは doctest のオプションを受け付ける（例: `-tc='*Navigator*'` でテストケースを絞り込む）。

### 5.2 サンプルのテスト（run_tests.sh）

サンプル（`main.cpp`）を1ケースずつ別プロセスで実行し、出力と証跡を残すテスト。
サンプルの仕様を確認するもので、モジュールテストの代わりにはしない。
libArgs と libGdb が使っている。`run_tests.sh` は次を守る。

- どのディレクトリから呼ばれても動くよう、最初にスクリプト自身のディレクトリへ移動する。
- ケース表は `cases/*.tsv`（タブ区切り・UTF-8・LF。`#` で始まる行はコメント）とする。
- 結果と証跡は `generated/` に出力する。
- 終了コードは 0=全件 良、1=否あり、2=準備不備 とする。
- gdb を使う場合は `--gdb` オプションで切り替える（CI は gdb があれば `--gdb` を付けて呼ぶ。
  GitHub Actions では gdb を入れてから実行するので、`--gdb` まで検証される）。
- `run_tests.sh` には実行権限を付けて登録する（`git update-index --chmod=+x`）。
- 連想配列（`declare -A`）を使う場合は `bash 4+` を前提とし、README に明記する（macOS 標準の bash 3.2 では動かない）。

## 6. Git 管理

- `generated/` はルートの `.gitignore`（`/lib*/generated/`、`/tests/generated/`）で除外する。
  ライブラリごとの `.gitignore` は作らない。
- doctest は submodule のため、clone するときは `git clone --recurse-submodules` を使う。
  submodule なしで clone した場合は、`git submodule update --init` で取得する。
  取得していない状態で `make -C tests` を実行すると、この手順を表示して止まる。
- `generated/` に `.gitkeep` などの管理ファイルを置かない（`make clean` で消えるため）。
- 空のディレクトリを作らない。Git は空のディレクトリを管理しないため、他の環境に存在しない。

## 7. 利用側への取り込み

利用側は、`libXxx/libXxx/` を取り込み、次のどちらかでビルドする。

- ソースを一緒にビルドする: `-I <libXxx のディレクトリ>` を指定し、`libXxx/libXxx/*.cpp` を
  利用側のビルドに加える。
- `.a` をリンクする: `make -C <libXxx のディレクトリ> lib` で `generated/libXxx.a` を作り、
  `-I <libXxx のディレクトリ>` と `<libXxx のディレクトリ>/generated/libXxx.a` を指定する。

`.a` は、ビルドしたコンパイラの版・`-std`・ABI 設定に依存する。利用側と同じ環境で作り直して使い、
別環境でビルドした `.a` を持ち込まない。

ライブラリ間で依存する場合（例: libArgs と libConf を併用する）は、それぞれのディレクトリを
`-I` に指定し、両方の `.a`（またはソース）をリンクする。依存関係は利用する側の README に書く。

## 8. 新しいライブラリを追加するときの確認事項

- [ ] ディレクトリ名が `libXxx` で、本体が `libXxx/libXxx/` にある
- [ ] `Makefile` が `all` / `lib` / `clean` を持ち、生成物を `generated/` だけに出力する
- [ ] ソースの include が `#include "libXxx/xxx.hpp"` の形になっている
- [ ] README に4章の項目（特に対応する C++ 標準）を書いた
- [ ] `tests/libXxx/` にモジュールテストを置き、`tests/Makefile`（`TEST_LIBS` / `ASAN_LIBS` / `$(eval ...)`）に追加した（5.1）
- [ ] エージェント向け作業規則が必要な場合は `libXxx/AGENTS.md` を用意した（`libTemplate/AGENTS.md` を参照）
- [ ] `run_tests.sh` を置く場合、5.2 の約束を守っている
- [ ] ルートの README のライブラリ一覧に追加した
- [ ] `generated/` の生成物をコミット対象にしていない

## 9. 未決事項

次の事項は、このルールではまだ決めていない。

- 版の付け方（リポジトリ全体のタグか、ライブラリごとのタグか）と、利用側での版の固定方法
  （`git submodule` / `git subtree` / コピー）。
- 名前空間の規則。現状は `args`、`cui`（`libMenu`）、`util`（`libTokenizer`）、`SampleTarget` があり、`libConf` の
  `ConfigManager` は名前空間を持たない。
- リポジトリ全体で揃える C++ 標準の下限（現状は C++11 と C++17 が混在する）。
