#!/bin/bash
# ============================================================
# gdb_probe.hpp が、最適化の有無で実行ファイルにどう残るかを確かめる（Issue #44 の 4、#40 の 4）
#
# 小さなプログラムを -O0 と -O2 でビルドし、それぞれ次を確認する。
#   1. 実行ファイルに gdb_probe の関数が残っている（nm -C）
#   2. gdb が rbreak ^gdb_probe で止まり、ラベルと value の値を表示できる（gdb があるときだけ）
#
# 使い方（リポジトリのルートで）:  make -C tests libGdb   （tests/Makefile から呼ばれる）
#   単体で動かすとき:               bash tests/libGdb/probe_build_check.sh
# 必要なもの: g++、nm。gdb が無ければ 2 は飛ばす（飛ばしたことを表示する）。
# 終了コード: 0=全件成功 / 1=失敗あり / 2=g++ か nm が無い
# ============================================================
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
SRC="${LIBGDB_SRC:-${HERE}/../../libGdb}"   # gdb_probe.hpp を含む libGdb ディレクトリ（旧版との比較用に差し替え可）
[ -f "${SRC}/libGdb/gdb_probe.hpp" ] || { echo "見つかりません: ${SRC}/libGdb/gdb_probe.hpp" >&2; exit 1; }

for c in g++ nm; do
  command -v "$c" >/dev/null 2>&1 || { echo "${c} が見つかりません（このチェックには g++ と nm が必要です）" >&2; exit 2; }
done
HAS_GDB=0
command -v gdb >/dev/null 2>&1 && HAS_GDB=1
LIMIT=()
command -v timeout >/dev/null 2>&1 && LIMIT=(timeout -k 5 60)

WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT

FAILED=0
CHECKED=0
check() {  # check <説明> <条件が真なら 0>
  CHECKED=$((CHECKED + 1))
  if [ "$2" -eq 0 ]; then
    echo "  ok   $1"
  else
    echo "  FAIL $1"
    FAILED=$((FAILED + 1))
  fi
}

cat > "${WORK}/probe_main.cpp" <<'EOF'
#include <vector>

#include "libGdb/gdb_probe.hpp"

// argc が 1 のとき、number は 42。最適化で number が消えると gdb の表示が変わる
int main(int argc, char **) {
  int number = argc + 41;
  std::vector<int> items(static_cast<std::size_t>(argc), 7);
  gdb_probe("number", number);
  gdb_probe("items", items);
  return static_cast<int>(items.size()) - 1;
}
EOF

# run_tests.sh が作る probe.gdb と同じ形（観測点で止まり、ラベルと value を表示して続行する）
cat > "${WORK}/probe.gdb" <<'EOF'
set pagination off
set confirm off
set breakpoint pending on
rbreak ^gdb_probe
commands
  silent
  printf "\n[GDB] === probe: %s ===\n", label
  p value
  continue
end
run
EOF

for opt in O0 O2; do
  echo "[-${opt}]"
  bin="${WORK}/probe_${opt}"
  if ! g++ -g3 "-${opt}" -std=c++11 -Wall -Wextra -I "$SRC" -o "$bin" "${WORK}/probe_main.cpp" 2> "${WORK}/build_${opt}.log"; then
    cat "${WORK}/build_${opt}.log" >&2
    check "-${opt} でビルドできる" 1
    continue
  fi
  check "-${opt} でビルドできる" 0

  check "-${opt}: 実行ファイルに gdb_probe の関数が残る（nm）" \
    "$(nm -C "$bin" | grep -q 'gdb_probe<'; echo $?)"

  if [ "$HAS_GDB" = "1" ]; then
    log="${WORK}/gdb_${opt}.log"
    "${LIMIT[@]+"${LIMIT[@]}"}" gdb -q -batch -x "${WORK}/probe.gdb" --args "$bin" < /dev/null > "$log" 2>&1
    check "-${opt}: gdb が観測点 number で止まる" "$(grep -q '^\[GDB\] === probe: number ===' "$log"; echo $?)"
    check "-${opt}: gdb が観測点 items で止まる" "$(grep -q '^\[GDB\] === probe: items ===' "$log"; echo $?)"
    check "-${opt}: value の値（42）が表示される" "$(grep -q '42' "$log"; echo $?)"
    check "-${opt}: 値が <optimized out> にならない" "$(grep -q 'optimized out' "$log"; [ $? -ne 0 ]; echo $?)"
    if [ "$FAILED" -ne 0 ]; then
      echo "  --- gdb の出力（-${opt}）---"
      sed 's/^/  | /' "$log"
    fi
  else
    echo "  skip -${opt}: gdb が無いため、gdb での確認は飛ばす"
  fi
done

echo "----------------------------------------"
# 参考（成否には影響しない）: version 1 の形（volatile の位置が誤り）だと -O2 でどうなるか。
# volatile の位置を直したことが効いているかを、同じ環境で比べるために表示する。
echo "[参考] version 1 の形（volatile の位置が誤り）で -O2 にした場合"
mkdir -p "${WORK}/old/libGdb"
sed -e 's/const char \*volatile l/volatile const char *l/' \
    -e 's/const void \*volatile v/volatile const void *v/' \
    "${SRC}/libGdb/gdb_probe.hpp" > "${WORK}/old/libGdb/gdb_probe.hpp"
if g++ -g3 -O2 -std=c++11 -I "${WORK}/old" -o "${WORK}/probe_old_O2" "${WORK}/probe_main.cpp" 2>/dev/null; then
  if nm -C "${WORK}/probe_old_O2" | grep -q 'gdb_probe<'; then
    echo "  gdb_probe の関数は残る（この g++ では、volatile の位置が誤っていても消えない）"
  else
    echo "  gdb_probe の関数は消える（volatile の位置を直したことが効いている）"
  fi
else
  echo "  ビルドできなかったため、比べられない"
fi

echo "----------------------------------------"
if [ "$FAILED" -ne 0 ]; then
  echo "gdb_probe のビルド確認: ${CHECKED} 件中 ${FAILED} 件が失敗"
  exit 1
fi
echo "gdb_probe のビルド確認: ${CHECKED} 件すべて成功"
exit 0
