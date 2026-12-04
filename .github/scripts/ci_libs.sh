#!/usr/bin/env bash
# ============================================================
# リポジトリ直下の各ライブラリディレクトリを順に検証する（CI の実体）。
# 入口は .github/ci.sh。ci.yml は ci.sh を呼び、ci.sh がこのファイルを呼ぶ。
#
# 対象: 直下のディレクトリのうち Makefile を持つもの（このファイルの変更なしで自動追加）
#   1. make でビルドする
#   2. run_tests.sh があれば実行し、終了コードで合否を判定する
#      - gdb があり、run_tests.sh が --gdb に対応していれば --gdb 付きで実行する
#
# GitHub Actions 上（GITHUB_ACTIONS=true）では gdb を必須にする。ランナーイメージに
# gdb が入っていないため apt で入れ、入れられなければ失敗する（--gdb の検証を黙って飛ばさない）。
# 手元で実行する場合は、gdb が無ければ --gdb なしで実行する。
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
cd "$ROOT_DIR"

if [ "${GITHUB_ACTIONS:-}" = "true" ] && ! command -v gdb >/dev/null 2>&1; then
  echo "Installing gdb for the --gdb tests"
  if ! { sudo apt-get update -qq && sudo apt-get install -y -qq --no-install-recommends gdb; }; then
    echo "::error::gdb could not be installed" >&2
    exit 1
  fi
fi

HAS_GDB=0
if command -v gdb >/dev/null 2>&1; then
  HAS_GDB=1
  # debuginfod が有効だと、gdb がデバッグ情報をネットワークから取りに行く（遅く、結果が環境に依存する）
  unset DEBUGINFOD_URLS
  gdb --version | head -n 1
else
  echo "gdb is not available; run_tests.sh runs without --gdb."
fi

passed=()
failed=()

for dir in */; do
  lib="${dir%/}"
  [ -f "$lib/Makefile" ] || continue

  echo "::group::$lib"
  status=0

  echo "[$lib] make"
  if ! make -C "$lib"; then
    echo "::error::[$lib] build failed"
    status=1
  fi

  if [ "$status" -eq 0 ] && [ -f "$lib/run_tests.sh" ]; then
    test_args=()
    if [ "$HAS_GDB" -eq 1 ] && grep -q -- '--gdb' "$lib/run_tests.sh"; then
      test_args=(--gdb)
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

if [ "${#passed[@]}" -eq 0 ] && [ "${#failed[@]}" -eq 0 ]; then
  echo "No library directory with a Makefile was found." >&2
  exit 1
fi

if [ "${#failed[@]}" -gt 0 ]; then
  exit 1
fi
