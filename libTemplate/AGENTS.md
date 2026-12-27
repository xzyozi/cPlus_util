# libTemplate 新規ライブラリ作成規則

`libTemplate` をコピーして新しい `libXxx/` を作成するときのエージェント向け作業規則。
構成ルールの正本は [ライブラリ構成ルール](../docs/LIBRARY_STRUCTURE.md) を参照する。

## 1. 役割分担（触ってよい範囲）

| 区分 | ファイル | 扱い |
| --- | --- | --- |
| 作成・編集 | `libXxx/libXxx/*.hpp`, `*.cpp`, `main.cpp`, `Makefile`, `README.md`, `tests/libXxx/*_test.cpp` | コピー後に名称と実装を置き換える |
| 追記のみ | `tests/Makefile`, `.github/workflows/ci.yml`（`sanitizer` ジョブ対象）, ルート `README.md`（ライブラリ一覧） | 新しい `libXxx` の 1 行／1 項目だけを足す |
| 変更禁止 | `libTemplate/` 正本、`docs/LIBRARY_STRUCTURE.md`、`.github/scripts/*` | 規約自体を変える場合は別 Issue にする |
| 管理外 | `libXxx/generated/`, `tests/generated/` | 直接編集・コミットしない |

## 2. 守るべき契約

- ディレクトリ名は `lib` + 先頭大文字（`libXxx`）、本体は `libXxx/libXxx/` に配置し、利用側 include は `#include "libXxx/xxx.hpp"` にする。
- `Makefile` は `all`（`.a` をリンクしたサンプル作成）/ `lib`（`.a` のみ）/ `clean` を持ち、`-Wall -Wextra -Wconversion` とリンク時 `$(CXXFLAGS)` を維持する。
- 既定の C++ 標準は **C++17**（古い環境向けは C++11 と README に明記）。
- 名前空間は他ライブラリと衝突しない固有の名前を付け、`using namespace` をヘッダに書かない。
- サンプルのケース表テスト（`run_tests.sh`）を付ける場合のみ [構成ルール 5.2](../docs/LIBRARY_STRUCTURE.md#52-サンプルのテストrun_testssh) に従う（`declare -A` を使う場合は bash 4+ 前提を README に明記）。

## 3. 作業の流れ

1. `libTemplate/` → `libXxx/`、`tests/libTemplate/` → `tests/libXxx/` をコピーする。
2. ファイル名・ヘッダガード・名前空間・`Makefile` の `LIBNAME`・`README.md`（4 章の必須項目）を対象に合わせて書き換える。
3. 公開 API と doctest（正常系・異常系・境界値）を実装し、`tests/Makefile`・`ci.yml`（`sanitizer`）・ルート `README.md` へ登録する。
4. 下記「完了条件」をすべて満たして PR を作成する。

## 4. 禁止事項

- 外部ライブラリ依存を無断で追加しない（標準ライブラリのみ）。
- テストコードを `libXxx/` 配下に置かない（必ず `tests/libXxx/`）。
- ビルド済みの `.a` や `generated/` をコミットしない。
- `libXxx/` を作るときに `libTemplate/` 本体を書き換えない。

## 5. 完了条件（検証）

- `make -C libXxx clean && make -C libXxx` が警告ゼロで成功すること。
- `make -C tests libXxx` が全件成功すること。
- ASan + UBSan ビルド（`make -C tests CXX="g++ -fsanitize=address,undefined -fno-omit-frame-pointer" libXxx`）がエラー・リークなしで成功すること。
- 対象本体 `libXxx/libXxx/*.cpp` の行カバレッジ（C0）が **80% 程度** を目安に確保できていること（厳密な不合格ゲートではない。未到達箇所がある場合は理由を残す）。
- `python3 .github/scripts/validate_docs.py libXxx` がエラー 0 件であること。
