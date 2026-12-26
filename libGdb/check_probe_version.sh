#!/bin/bash
# ============================================================
# libGdb/libGdb/gdb_probe.hpp の正本とコピー先の版ずれを比較する
#
# 使い方:
#   ./libGdb/check_probe_version.sh <コピー先の gdb_probe.hpp のパス>
#
# 終了コード:
#   0 = 完全一致
#   1 = version または内容に差分あり
#   2 = 準備不備（引数不足、またはファイルが見つからない）
# ============================================================
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CANONICAL="${LIBGDB_CANONICAL_PROBE:-${HERE}/libGdb/gdb_probe.hpp}"

if [ "$#" -ne 1 ]; then
  echo "使い方: $0 <コピー先の gdb_probe.hpp のパス>" >&2
  exit 2
fi

TARGET="$1"

if [ ! -f "$CANONICAL" ]; then
  echo "正本が見つかりません: ${CANONICAL}" >&2
  exit 2
fi
if [ ! -f "$TARGET" ]; then
  echo "コピー先が見つかりません: ${TARGET}" >&2
  exit 2
fi

extract_version() {
  local file="$1"
  local ver
  ver="$(sed -n 's|^//[[:space:]]*version:[[:space:]]*\([0-9][0-9]*\).*$|\1|p' "$file" | head -n 1)"
  if [ -n "$ver" ]; then
    printf '%s' "$ver"
  else
    printf '不明'
  fi
}

# C/C++ コメント（// と /* ... */）と空行・行末空白を除いた実コードを出力する
strip_comments() {
  awk '
    {
      line = $0
      out = ""
      i = 1
      len = length(line)
      while (i <= len) {
        c = substr(line, i, 1)
        c2 = substr(line, i, 2)
        if (in_block) {
          if (c2 == "*/") {
            in_block = 0
            i += 2
          } else {
            i += 1
          }
        } else {
          if (c2 == "//") {
            break
          } else if (c2 == "/*") {
            in_block = 1
            i += 2
          } else {
            out = out c
            i += 1
          }
        }
      }
      sub(/[[:space:]]+$/, "", out)
      if (out ~ /[^[:space:]]/) {
        print out
      }
    }
  ' "$1"
}

VER_CANON="$(extract_version "$CANONICAL")"
VER_TARGET="$(extract_version "$TARGET")"

if cmp -s "$CANONICAL" "$TARGET"; then
  echo "一致: 正本とコピー先は同じです（version: ${VER_CANON}）"
  exit 0
fi

TMP_CANON="$(mktemp)"
TMP_TARGET="$(mktemp)"
trap 'rm -f "$TMP_CANON" "$TMP_TARGET"' EXIT

if [ "$VER_CANON" != "$VER_TARGET" ]; then
  echo "不一致: version が異なります（正本: ${VER_CANON} / コピー先: ${VER_TARGET}）"
else
  strip_comments "$CANONICAL" > "$TMP_CANON"
  strip_comments "$TARGET" > "$TMP_TARGET"
  if cmp -s "$TMP_CANON" "$TMP_TARGET"; then
    echo "不一致: 内容が違う（動作には影響しない可能性：コメントまたは空行のみの差分、version: ${VER_CANON}）"
  else
    echo "不一致: version は同じ（${VER_CANON}）ですが、コードに差分があります"
  fi
fi

diff -u "$CANONICAL" "$TARGET" || true
exit 1
