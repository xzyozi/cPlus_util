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

## 構成ルール

ディレクトリ構成、Makefile のターゲット、生成物の置き場所、利用側への取り込み方法は
[ライブラリ構成ルール](docs/LIBRARY_STRUCTURE.md) にまとめている。

## ビルドとテスト

```bash
make -C libArgs           # generated/libArgs.a と generated/libArgsSample を作る
make -C libArgs lib       # generated/libArgs.a だけを作る
bash libArgs/run_tests.sh # ケース表のテスト（run_tests.sh があるライブラリのみ）
make -C libArgs clean     # generated/ を削除
bash .github/ci.sh        # CI と同じ手順で全ライブラリをビルド・テストする
```

実行環境は Linux（g++ + GNU make + bash）。libGdb の `--gdb` テストには gdb が必要。
