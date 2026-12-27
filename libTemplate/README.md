# libTemplate 新規ライブラリ作成用テンプレート

`docs/LIBRARY_STRUCTURE.md` に準拠し、`AGENTS.md` を同梱した **新規 `libXxx/` 作成用の動く雛形**（Issue #73）。
`libTemplate` 自体が CI（ビルド・doctest・ASan/UBSan）で常時検証される。

## 実行環境

- Linux + g++ + make（外部ライブラリには依存しない。既定は **C++17**）
  - 古い環境向けライブラリとしてコピーする場合は `Makefile` の `-std=c++17` を `-std=c++11` へ変更する。

## ディレクトリ構成

```text
libTemplate/
├── AGENTS.md                 # エージェント向け作業規則（薄い規則＋リンク）
├── README.md                 # 本ファイル（構成ルール 4 章準拠）
├── Makefile                  # ビルド定義（all / lib / clean。出力は generated/）
├── main.cpp                  # 最小の動作確認サンプル
├── libTemplate/              # ライブラリ本体（利用側へ渡すのはここだけ）
│   ├── template.hpp
│   └── template.cpp
└── generated/                # obj・.a・実行ファイル。管理外（make clean で削除）
```

構成のルールは [ライブラリ構成ルール](../docs/LIBRARY_STRUCTURE.md) に従う。

## 使い方

```bash
cd libTemplate
make                          # generated/libTemplate.a と generated/libTemplateSample を作る
make lib                      # generated/libTemplate.a だけを作る
./generated/libTemplateSample # Hello, libTemplate! を出力
make clean                    # generated/ を削除
```

モジュールテストはリポジトリ直下の `tests/libTemplate/` にある。リポジトリのルートで
`make -C tests libTemplate` を実行する（doctest の submodule が必要）。

## プログラムからの使い方

利用側では `-I <libTemplate のディレクトリ>` を指定して `#include "libTemplate/template.hpp"` と書き、
`libTemplate/*.cpp` を一緒にビルドするか、`make lib` で作った `generated/libTemplate.a` をリンクする。

```cpp
#include <iostream>
#include "libTemplate/template.hpp"

int main() {
    std::cout << tmpl::formatGreeting("world") << "\n";
    return 0;
}
```

### 新しい `libXxx/` を作るとき

詳細は [AGENTS.md](AGENTS.md) を参照。

1. `libTemplate/` を `libXxx/` へ、`tests/libTemplate/` を `tests/libXxx/` へコピーする。
2. ディレクトリ名・ファイル名・ヘッダガード・名前空間（`tmpl` → 対象名）・`LIBNAME` を置き換える。
3. `tests/Makefile`、`.github/workflows/ci.yml`（`sanitizer` ジョブ）、ルート `README.md` へ追記する。
4. `run_tests.sh`（ケース表テスト）が必要な場合のみ、`libArgs/run_tests.sh` や `libGdb/run_tests.sh` を参考に足す。

## 制約

- 雛形として最小限の実装のみを持つ（実務ロジックは持たない）。
- スレッド安全性・例外方針は、派生先ライブラリごとに設計・明記する。
