# libTokenizer 文字列トークン解析ライブラリ

空白で区切った文字列をトークンに分け、UTF-8 検証のうえで整数・小数・文字列に振り分ける
静的ユーティリティライブラリ。`libMenu` から独立ライブラリとして分離したもの（Issue #33 の 5）。

## 実行環境

- Linux + g++ 8 以降 + make（外部ライブラリには依存しない。C++17）
  - 浮動小数点数の文字列化は `snprintf` と `strtod` で行う（`std::to_chars` の浮動小数点版は使わない）

## ディレクトリ構成

```text
libTokenizer/
├── README.md
├── Makefile                     # ビルド。出力は generated/
├── main.cpp                     # 動作確認用デモ
├── libTokenizer/                # ライブラリ本体（利用側へ渡すのはここだけ）
│   └── tokenizer.hpp/.cpp       # Tokenizer（namespace util）
└── generated/                   # obj・.a・実行ファイル。管理外（make clean で削除）
```

構成のルールは [ライブラリ構成ルール](../docs/LIBRARY_STRUCTURE.md) に従う。

## 使い方

```bash
cd libTokenizer
make                         # generated/libTokenizer.a と generated/libTokenizerSample を作る
make lib                     # generated/libTokenizer.a だけを作る
./generated/libTokenizerSample
make clean                   # generated/ を削除
```

モジュールテストはリポジトリ直下の `tests/libTokenizer/` にある。リポジトリのルートで
`make -C tests libTokenizer` を実行する（doctest の submodule が必要）。

## プログラムからの使い方

利用側では `-I <libTokenizer のディレクトリ>` を指定して `#include "libTokenizer/tokenizer.hpp"` と書き、
`libTokenizer/*.cpp` を一緒にビルドするか、`make lib` で作った `generated/libTokenizer.a` をリンクする。

```cpp
#include <iostream>
#include "libTokenizer/tokenizer.hpp"

using util::Tokenizer;

auto tokens = Tokenizer::filterValidTokens(Tokenizer::splitWords("10 2.5 abc"));
auto pv = Tokenizer::parseTokens(tokens);
Tokenizer::printParsed(pv, std::cout); // 出力ストリームを指定可能（既定: std::cout）

auto sv = Tokenizer::parseToStrVector(tokens, Tokenizer::TagStyle::Prefix);
// sv = {"INT:10", "FLOAT:2.5", "STR:abc"}
```

## 仕様

- `filterValidTokens` は、UTF-8 として不正なトークンと、タブ・改行・復帰以外の制御文字を含むトークンを除く。
  UTF-8 の検査は RFC 3629 に従い、冗長な表現、サロゲート（U+D800〜U+DFFF）、U+10FFFF を超える値も不正とする。
- `long long` の範囲を超える整数は `double` として扱う。`double` の範囲も超える値は文字列として扱う。
- `parseToStrVector` の小数は、元の値に戻せる最短の文字列にする（`0.1` → `0.1`、`1e-20` → `1e-20`、
  `3.0` → `3`）。固定小数点と指数表記のうち短い方になる。

## 制約

- `normalizeDoubleToString` は `std::snprintf` / `std::strtod` を使用するため、`LC_NUMERIC` が C ロケール（小数点 `.`）であることを前提とする。
- 判定に使う `static std::regex` はマルチスレッドでの利用に注意が必要（`tokenizer.hpp` のコメント参照）。
- スレッドセーフではない。
