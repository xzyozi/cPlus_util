#!/bin/bash
# ============================================================
# libGdb/check_probe_version.sh の回帰テスト（Issue #49 / #50）
#
# 使い方（リポジトリのルートで）:  make -C tests libGdb   （tests/Makefile から呼ばれる）
#   単体で動かすとき:               bash tests/libGdb/check_probe_version_test.sh
# 終了コード: 0=全件成功 / 1=失敗あり
# ============================================================
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
SCRIPT="${HERE}/../../libGdb/check_probe_version.sh"
CANONICAL="${HERE}/../../libGdb/libGdb/gdb_probe.hpp"

[ -f "$SCRIPT" ] || { echo "見つかりません: ${SCRIPT}" >&2; exit 1; }
[ -f "$CANONICAL" ] || { echo "見つかりません: ${CANONICAL}" >&2; exit 1; }

WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT

FAILED=0
CHECKED=0
check() { # check <説明> <条件が真なら 0>
  CHECKED=$((CHECKED + 1))
  if [ "$2" -eq 0 ]; then
    echo "  ok   $1"
  else
    echo "  FAIL $1"
    FAILED=$((FAILED + 1))
  fi
}

# --- 1. 完全一致 ---------------------------------------------
echo "[1] 完全一致"
cp "$CANONICAL" "${WORK}/same.hpp"
out="$(bash "$SCRIPT" "${WORK}/same.hpp" 2>&1)"; rc=$?
check "終了コード 0" "$([ "$rc" -eq 0 ]; echo $?)"
check "「一致」と version を表示" "$(printf '%s' "$out" | grep -q '一致:.*version: 2'; echo $?)"

# --- 2. version が違う ---------------------------------------
echo "[2] version 不一致"
sed 's|^// version: 2|// version: 1|' "$CANONICAL" > "${WORK}/old_ver.hpp"
out="$(bash "$SCRIPT" "${WORK}/old_ver.hpp" 2>&1)"; rc=$?
check "終了コード 1" "$([ "$rc" -eq 1 ]; echo $?)"
check "version 不一致を表示（正本: 2 / コピー先: 1）" "$(printf '%s' "$out" | grep -q 'version が異なります（正本: 2 / コピー先: 1）'; echo $?)"

# --- 3. コメントだけ違う（version は同じ） -------------------
echo "[3] コメント・空行のみの差分"
{
  cat "$CANONICAL"
  printf '\n// コピー先メモ\n/* block comment */\n'
} > "${WORK}/comment_only.hpp"
out="$(bash "$SCRIPT" "${WORK}/comment_only.hpp" 2>&1)"; rc=$?
check "終了コード 1" "$([ "$rc" -eq 1 ]; echo $?)"
check "動作には影響しない可能性と区別表示" "$(printf '%s' "$out" | grep -q '動作には影響しない可能性'; echo $?)"

# --- 4. コードが違う（version は同じ） -----------------------
echo "[4] コード差分（version 同じ）"
sed 's|(void)v;|(void)v; (void)0;|' "$CANONICAL" > "${WORK}/code_diff.hpp"
out="$(bash "$SCRIPT" "${WORK}/code_diff.hpp" 2>&1)"; rc=$?
check "終了コード 1" "$([ "$rc" -eq 1 ]; echo $?)"
check "コードに差分ありと表示" "$(printf '%s' "$out" | grep -q 'コードに差分があります'; echo $?)"

# --- 5. ファイルなし / 引数なし ------------------------------
echo "[5] 準備不備（終了コード 2）"
out="$(bash "$SCRIPT" "${WORK}/missing.hpp" 2>&1)"; rc=$?
check "ファイルなしで終了コード 2" "$([ "$rc" -eq 2 ]; echo $?)"
out="$(bash "$SCRIPT" 2>&1)"; rc=$?
check "引数なしで終了コード 2" "$([ "$rc" -eq 2 ]; echo $?)"

echo "----------------------------------------"
if [ "$FAILED" -ne 0 ]; then
  echo "check_probe_version.sh の回帰テスト: ${CHECKED} 件中 ${FAILED} 件が失敗"
  exit 1
fi
echo "check_probe_version.sh の回帰テスト: ${CHECKED} 件すべて成功"
exit 0
