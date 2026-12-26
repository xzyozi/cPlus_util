# libGdb エージェント作業規則

`libGdb` を雛形にして新しいテスト対象を追加・修正するときの作業規則。
詳細な手順と契約は [テストコード作成手順](docs/TEST_CREATION_GUIDE.md) を参照する。

## 1. 役割分担（触ってよい範囲）

| 区分 | ファイル | 扱い |
| --- | --- | --- |
| 作ってよい | `main.cpp`、`sampleTarget.*`（または `<name>Test.*`）、`cases/*.tsv`、`Makefile` の依存部分 | 対象ごとに作成・編集する |
| 設定のみ可 | `run_tests.sh` 先頭の「対象ごとに変える設定」 | 実行ファイル名・引数・既定タイムアウトのみ変更可 |
| 変更禁止 | `libGdb/gdb_probe.hpp`（コピー先）、`generated/probe.gdb`、`make_summary.sh`、`run_tests.sh` の判定ロジック | 不具合・改善が必要なときは `libGdb` 正本を直す Issue を起こす |
| 管理外 | `generated/` | 直接編集・コミットしない |

## 2. 出力の約束

ドライバの出力行（`IN_*=` / `RET=` / `VALUE=`）、4 列のケース表、判定方針（終了コードは判定に使わない）、`gdb_probe(label, value)` の規約は、[テストコード作成手順「出力の約束」](docs/TEST_CREATION_GUIDE.md#出力の約束) に従う。

## 3. 作業の流れ

1. 雛形ファイルをコピーし、`./check_probe_version.sh <コピー先の gdb_probe.hpp>` で正本との一致を確認する。
2. ドライバ（`main.cpp`）と対象／モックを実装する。
3. `cases/*.tsv` に期待値を定義する。
4. ビルドしてテストを実行し、[手順書の完了チェックリスト](docs/TEST_CREATION_GUIDE.md#7-完了チェックリスト) を確認する。

## 4. 禁止事項

- コピー先の `gdb_probe.hpp` を直接修正しない（変更は正本で行い、動作変更時のみ `version` を上げる）。
- テスト側で `gdb_probe` で始まる名前の関数（例: `gdb_probe_init`）を作らない（`rbreak ^gdb_probe` が誤爆する）。
- 試験対象やモックから `RET=` / `VALUE=` / `IN_` で始まる行を出さない（判定が誤認する）。
- 観測点（`gdb_probe`）を使うビルドで `-O0` を外さない（実機 `-O2` は未確認）。

## 5. 完了条件（検証）

- 既定の `./run_tests.sh` が `否` なし・終了コード `0` であること。
  - `--gdb` は**デフォルトでは必須にしない**（付けない場合は gdb を使わない）。`--gdb` を指定した場合のみ、観測点の停止と証跡の採取を確認する。
- ケース表とドライバが「出力の約束」に従っていること。
- `./check_probe_version.sh <コピー先の gdb_probe.hpp>` が終了コード `0`（正本と一致）であること。
