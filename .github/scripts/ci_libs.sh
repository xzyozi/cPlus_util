#!/usr/bin/env bash
# ============================================================
# リポジトリ直下の各ライブラリディレクトリを順に検証する（CI の実体）。
# 入口は .github/ci.sh。ci.yml は ci.sh を呼び、ci.sh がこのファイルを呼ぶ。
#
# 対象: 直下のディレクトリのうち Makefile を持つもの（このファイルの変更なしで自動追加）
#   1. make でビルドする
#   2. run_tests.sh があれば実行し、終了コードで合否を判定する
#      - gdb があり、run_tests.sh が --gdb の引数処理（"--gdb)" の行）を持てば --gdb 付きで実行する
#
# GitHub Actions 上（GITHUB_ACTIONS=true）では gdb を必須にする。ランナーイメージに
# gdb が入っていないため apt で入れ、入れられなければ失敗する（--gdb の検証を黙って飛ばさない）。
# 手元で実行する場合は、gdb が無ければ --gdb なしで実行する。
#
# 終了時に、gdb のバージョンと --gdb で実行したライブラリを出力する（ログと GitHub Actions の
# Summary）。GitHub Actions 上で --gdb 付きで動いたライブラリが 1 つも無ければ失敗にする。
#
# 1 つでも失敗したら、全ライブラリを処理した後に終了コード 1 で終わる。
# ============================================================
set -uo pipefail

for command in g++ make; do
  if ! command -v "$command" >/dev/null 2>&1; then
    echo "Required command not found: $command" >&2
    exit 1
  fi
done

# このファイルは .github/scripts/ にあるため、リポジトリルートは 2 つ上。
ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cd "$ROOT_DIR" || exit 1

if [ "${GITHUB_ACTIONS:-}" = "true" ] && ! command -v gdb >/dev/null 2>&1; then
  echo "Installing gdb for the --gdb tests"
  if ! { sudo apt-get update -qq && sudo apt-get install -y -qq --no-install-recommends gdb; }; then
    echo "::error::gdb could not be installed" >&2
    exit 1
  fi
fi

HAS_GDB=0
GDB_VERSION=""
if command -v gdb >/dev/null 2>&1; then
  HAS_GDB=1
  # debuginfod が有効だと、gdb がデバッグ情報をネットワークから取りに行く（遅く、結果が環境に依存する）
  unset DEBUGINFOD_URLS
  GDB_VERSION="$(gdb --version | head -n 1)"
  echo "$GDB_VERSION"
else
  echo "gdb is not available; run_tests.sh runs without --gdb."
fi

passed=()
failed=()
gdb_run=()      # --gdb 付きで実行したライブラリ
gdb_skipped=()  # --gdb 付きで実行しなかったライブラリ（run_tests.sh があるもの）

# lib* を先に処理し、tests/ は最後に実行する（辞書順だと libU... 以降で tests が先に回るため）
targets=()
for dir in */; do
  lib="${dir%/}"
  [ "$lib" = "tests" ] && continue
  [ -f "$lib/Makefile" ] || continue
  targets+=("$lib")
done
if [ -f "tests/Makefile" ]; then
  targets+=("tests")
fi

for lib in "${targets[@]}"; do

  echo "::group::$lib"
  status=0

  echo "[$lib] make"
  if ! make -C "$lib"; then
    echo "::error::[$lib] build failed"
    status=1
  fi

  if [ "$status" -eq 0 ] && [ -f "$lib/run_tests.sh" ]; then
    test_args=()
    # run_tests.sh が --gdb の引数処理（"--gdb)" で始まる case の行）を持つときだけ付ける。
    # コメントや使い方の文に "--gdb" と書いただけでは、対応とみなさない。
    if [ "$HAS_GDB" -eq 1 ] && grep -q -E '^[[:space:]]*--gdb\)' "$lib/run_tests.sh"; then
      test_args=(--gdb)
      gdb_run+=("$lib")
    else
      gdb_skipped+=("$lib")
    fi
    echo "[$lib] run_tests.sh ${test_args[*]:-}"
    if ! bash "$lib/run_tests.sh" "${test_args[@]}"; then
      echo "::error::[$lib] tests failed"
      status=1
    fi
  fi

  echo "::endgroup::"

  if [ "$status" -eq 0 ]; then
    passed+=("$lib")
  else
    failed+=("$lib")
  fi
done

echo "== CI summary =="
echo "passed: ${passed[*]:-(none)}"
echo "failed: ${failed[*]:-(none)}"
echo "gdb: ${GDB_VERSION:-(not installed)}"
echo "--gdb run: ${gdb_run[*]:-(none)}"
echo "--gdb not run: ${gdb_skipped[*]:-(none)}"

# GitHub Actions の実行画面（Summary）にも同じ内容を出す。ログを開かずに確認できる。
if [ -n "${GITHUB_STEP_SUMMARY:-}" ]; then
  {
    echo "## CI summary"
    echo ""
    echo "| 項目 | 内容 |"
    echo "| ---- | ---- |"
    echo "| passed | ${passed[*]:-(none)} |"
    echo "| failed | ${failed[*]:-(none)} |"
    echo "| gdb | ${GDB_VERSION:-(not installed)} |"
    echo "| --gdb で実行 | ${gdb_run[*]:-(none)} |"
    echo "| --gdb なしで実行 | ${gdb_skipped[*]:-(none)} |"
  } >> "$GITHUB_STEP_SUMMARY"
fi

# GitHub Actions 上では gdb を必須にしているので、--gdb 対応の run_tests.sh が
# 1 つも --gdb 付きで動かなかった場合は、検証が黙って抜けたとみなして失敗にする。
if [ "${GITHUB_ACTIONS:-}" = "true" ] && [ "${#failed[@]}" -eq 0 ] && [ "${#passed[@]}" -gt 0 ] && [ "${#gdb_run[@]}" -eq 0 ]; then
  echo "::error::no library was run with --gdb on GitHub Actions" >&2
  exit 1
fi

if [ "${#passed[@]}" -eq 0 ] && [ "${#failed[@]}" -eq 0 ]; then
  echo "No library directory with a Makefile was found." >&2
  exit 1
fi

if [ "${#failed[@]}" -gt 0 ]; then
  exit 1
fi
