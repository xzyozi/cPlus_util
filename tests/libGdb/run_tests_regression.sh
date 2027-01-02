#!/bin/bash
# ============================================================
# libGdb/run_tests.sh の回帰テスト（Issue #44 の 1・2・3・6 と、基本の判定）
#
# run_tests.sh と make_summary.sh を一時ディレクトリへコピーし、ドライバと gdb を
# 小さなスクリプト（スタブ）に差し替えて実行する。g++ も gdb も不要。
# 実際のリポジトリの generated/ には何も書かない。
#
# 使い方（リポジトリのルートで）:  make -C tests libGdb   （tests/Makefile から呼ばれる）
#   単体で動かすとき:               bash tests/libGdb/run_tests_regression.sh
# 終了コード: 0=全件成功 / 1=失敗あり
# ============================================================
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
SRC="${LIBGDB_SRC:-${HERE}/../../libGdb}"   # 旧版との比較など、別の libGdb を試すときだけ LIBGDB_SRC で差し替える
for f in run_tests.sh make_summary.sh; do
  [ -f "${SRC}/${f}" ] || { echo "見つかりません: ${SRC}/${f}" >&2; exit 1; }
done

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
check_rc() {  # check_rc <説明> <実際> <期待>
  if [ "$2" -eq "$3" ]; then check "$1" 0; else check "$1" 1; fi
}
check_cond() {  # check_cond <説明> <コマンド...>
  local desc="$1"; shift
  if "$@"; then check "$desc" 0; else check "$desc" 1; fi
}
contains() { grep -q -F -- "$2" "$1"; }  # contains <ファイル> <文字列>

# --- スタブ -------------------------------------------------
STUBBIN="${WORK}/stubbin"
mkdir -p "$STUBBIN"

# ドライバ: 引数は  sample <ケース名>
cat > "${WORK}/driver.sh" <<'EOF'
#!/bin/bash
case="$2"
echo "IN_CASE=${case}"
case "$case" in
  readstdin) read -r _unused ;;   # 標準入力を1行読む（ケース表を受け継ぐと、次の行が消える）
  hang)      sleep 30 ;;          # 時間切れの確認用
  binary)    printf 'NOISE=\000\355\240\200\n' ;;  # NUL・非 UTF-8 バイトを含む出力
esac
if [ "$case" = "err" ]; then
  echo "RET=ERR"; echo "VALUE=count=0"
else
  echo "RET=NML"; echo "VALUE=count=1"
fi
EOF

# gdb: -q -batch -x <script> --args <実行ファイル> <引数...> を受け、観測点の行を出して実行する
cat > "${STUBBIN}/gdb" <<'EOF'
#!/bin/bash
while [ $# -gt 0 ] && [ "$1" != "--args" ]; do shift; done
shift
if [ "${STUB_GDB_PROBE:-1}" = "1" ]; then
  printf '\n[GDB] === probe: stub ===\n(gdb) p value\n$1 = 1\n'
fi
exec "$@"
EOF

# date: 同じ秒に2回実行した状況を作るため、時刻を固定する
cat > "${STUBBIN}/date" <<'EOF'
#!/bin/bash
if [ -n "${STUB_DATE:-}" ]; then echo "$STUB_DATE"; else exec /bin/date "$@"; fi
EOF
chmod +x "${STUBBIN}/gdb" "${STUBBIN}/date" "${WORK}/driver.sh"

# --- 作業ディレクトリを作る ---------------------------------
new_workdir() {  # new_workdir <名前>  → $W に作ったディレクトリを入れる
  W="${WORK}/$1"
  mkdir -p "${W}/generated" "${W}/cases"
  cp "${SRC}/run_tests.sh" "${SRC}/make_summary.sh" "$W/"
  cp "${WORK}/driver.sh" "${W}/generated/libGdbSample"
}
tsv() {  # tsv <ファイル> <行...>  タブ区切りの行をそのまま書く
  local file="$1"; shift
  printf '%s\n' "$@" > "$file"
}
latest_result() { ls -1 "${W}"/generated/result_*.tsv | tail -n 1; }

T=$'\t'

# --- 1. 基本の判定と summary.html ---------------------------
echo "[1] 基本の判定"
new_workdir basic
tsv "${W}/cases/a.tsv" "A01${T}ok${T}NML${T}count=1" "A02${T}err${T}ERR${T}count=0"
out="$(cd "$W" && bash run_tests.sh 2>&1)"; rc=$?
check_rc "全件 良 のとき終了コード 0" "$rc" 0
check "良=2 否=0 と表示する" "$(printf '%s' "$out" | grep -q '良=2 否=0'; echo $?)"
check_cond "summary.html を作る" test -f "$(ls -1d "${W}"/generated/evidence/*/ | tail -n 1)summary.html"

# --- 2. #44-1: ドライバが標準入力を読んでも後続のケースが飛ばされない ----
echo "[2] 標準入力（Issue #44 の 1）"
new_workdir stdin
tsv "${W}/cases/a.tsv" "C01${T}ok${T}NML${T}count=1" "C02${T}readstdin${T}NML${T}count=1" "C03${T}ok${T}NML${T}count=1"
out="$(cd "$W" && bash run_tests.sh 2>&1)"; rc=$?
check "3 ケースとも実行する（良=3）" "$(printf '%s' "$out" | grep -q '良=3 否=0'; echo $?)"
check "C03 が結果ファイルに残る" "$(contains "$(latest_result)" 'C03'; echo $?)"
out="$(cd "$W" && PATH="${STUBBIN}:${PATH}" bash run_tests.sh --gdb 2>&1)"; rc=$?
check "--gdb でも 3 ケースとも実行する" "$(printf '%s' "$out" | grep -q '良=3 否=0'; echo $?)"

# --- 3. #44-2: ケース ID の重複 ------------------------------
echo "[3] ID 重複（Issue #44 の 2）"
new_workdir dup
tsv "${W}/cases/a.tsv" "D01${T}ok${T}NML${T}count=1" "D01${T}err${T}ERR${T}count=0"
out="$(cd "$W" && bash run_tests.sh 2>&1)"; rc=$?
check_rc "重複した行は 否 にして終了コード 1" "$rc" 1
check "詳細に「ID 重複」と出る" "$(printf '%s' "$out" | grep -q 'ID 重複'; echo $?)"
evd="$(ls -1d "${W}"/generated/evidence/*/ | tail -n 1)"
check "先のケースの証跡 D01.log が残る（IN_CASE=ok）" "$(contains "${evd}D01.log" 'IN_CASE=ok'; echo $?)"
check "summary.html の重複行は先の証跡を転記しない（実行せず）" "$(contains "${evd}summary.html" '（実行せず）'; echo $?)"
tsv "${W}/cases/b.tsv" "D01${T}ok${T}NML${T}count=1"
out="$(cd "$W" && bash run_tests.sh cases/a.tsv cases/b.tsv 2>&1)"
check "複数のケース表をまたぐ重複も検出する" "$(printf '%s' "$out" | grep -c 'ID 重複' | grep -q '^2$'; echo $?)"

# --- 4. #44-3: 同じ秒に 2 回実行 -----------------------------
echo "[4] 同じ秒の 2 回実行（Issue #44 の 3）"
new_workdir sametime
tsv "${W}/cases/a.tsv" "E01${T}ok${T}NML${T}count=1"
(cd "$W" && STUB_DATE=20260101_000000 PATH="${STUBBIN}:${PATH}" bash run_tests.sh >/dev/null 2>&1)
(cd "$W" && STUB_DATE=20260101_000000 PATH="${STUBBIN}:${PATH}" bash run_tests.sh >/dev/null 2>&1)
if [ -d "${W}/generated/evidence/20260101_000000" ] && [ -d "${W}/generated/evidence/20260101_000000_02" ]; then
  check "証跡のディレクトリが 2 つできる" 0
else
  check "証跡のディレクトリが 2 つできる" 1
fi
if [ -f "${W}/generated/result_20260101_000000.tsv" ] && [ -f "${W}/generated/result_20260101_000000_02.tsv" ]; then
  check "結果ファイルが 2 つできる" 0
else
  check "結果ファイルが 2 つできる" 1
fi
check "1 回目の結果が消えていない" "$(contains "${W}/generated/result_20260101_000000.tsv" 'E01'; echo $?)"
check_cond "2 回目の summary.html も作る" test -f "${W}/generated/evidence/20260101_000000_02/summary.html"

# --- 5. #44-6: 時間切れ --------------------------------------
echo "[5] 時間切れ（Issue #44 の 6）"
new_workdir timeout
tsv "${W}/cases/a.tsv" "H01${T}hang${T}NML${T}count=1" "H02${T}ok${T}NML${T}count=1"
start=$SECONDS
out="$(cd "$W" && CASE_TIMEOUT=1 bash run_tests.sh 2>&1)"; rc=$?
elapsed=$((SECONDS - start))
check_rc "時間切れのケースは 否（終了コード 1）" "$rc" 1
check "詳細に「時間切れ」と出る" "$(printf '%s' "$out" | grep -q '時間切れ'; echo $?)"
check "後続のケース H02 は実行される（良=1 否=1）" "$(printf '%s' "$out" | grep -q '良=1 否=1'; echo $?)"
check_cond "30 秒待たずに終わる（実測 ${elapsed} 秒）" test "$elapsed" -lt 20
out="$(cd "$W" && CASE_TIMEOUT=abc bash run_tests.sh 2>&1)"; rc=$?
check_rc "CASE_TIMEOUT が数値でないときは終了コード 2" "$rc" 2

# --- 6. --gdb の観測点の判定 ---------------------------------
echo "[6] --gdb の観測点の判定"
new_workdir gdb
tsv "${W}/cases/a.tsv" "G01${T}ok${T}NML${T}count=1"
out="$(cd "$W" && STUB_GDB_PROBE=1 PATH="${STUBBIN}:${PATH}" bash run_tests.sh --gdb 2>&1)"; rc=$?
check_rc "観測点の行があれば 良" "$rc" 0
out="$(cd "$W" && STUB_GDB_PROBE=0 PATH="${STUBBIN}:${PATH}" bash run_tests.sh --gdb 2>&1)"; rc=$?
check "観測点の行が無ければ 否" "$([ "$rc" -eq 1 ] && printf '%s' "$out" | grep -q '観測点(gdb_probe)で停止していない'; echo $?)"

# --- 7. #40-1 / #65: 見つからないケース表があっても残りを実行する ----
echo "[7] ケース表が見つからないときの継続実行（Issue #65）"
new_workdir missing
tsv "${W}/cases/a.tsv" "M01${T}ok${T}NML${T}count=1"
out="$(cd "$W" && bash run_tests.sh cases/missing.tsv cases/a.tsv 2>&1)"; rc=$?
check_rc "見つからないケース表があるときは終了コード 2" "$rc" 2
check "stderr に「ケース表が見つかりません」と出る" "$(printf '%s' "$out" | grep -q 'ケース表が見つかりません: cases/missing.tsv'; echo $?)"
check "残りのケース表 a.tsv は実行される（良=1 否=0）" "$(printf '%s' "$out" | grep -q '良=1 否=0'; echo $?)"
check "M01 が結果ファイルに残る" "$(contains "$(latest_result)" 'M01'; echo $?)"

# --- 8. #75-2: NUL / 非 UTF-8 バイトを含む出力でも誤判定しない ----
echo "[8] NUL / 非 UTF-8 バイトを含む出力の判定（Issue #75 の 2）"
new_workdir binary
tsv "${W}/cases/a.tsv" "N01${T}binary${T}NML${T}count=1"
out="$(cd "$W" && STUB_GDB_PROBE=1 PATH="${STUBBIN}:${PATH}" bash run_tests.sh --gdb 2>&1)"; rc=$?
check_rc "NUL / 非 UTF-8 を含んでも --gdb で 良（終了コード 0）" "$rc" 0
check "良=1 否=0 と表示する" "$(printf '%s' "$out" | grep -q '良=1 否=0'; echo $?)"

echo "----------------------------------------"
if [ "$FAILED" -ne 0 ]; then
  echo "run_tests.sh の回帰テスト: ${CHECKED} 件中 ${FAILED} 件が失敗"
  exit 1
fi
echo "run_tests.sh の回帰テスト: ${CHECKED} 件すべて成功"
exit 0
