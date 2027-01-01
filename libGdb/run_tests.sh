#!/bin/bash
# ============================================================
# libGdb: ケース表（cases/*.tsv）を1ケースずつ別プロセスで実行し、良/否を判定する
#
# 使い方（このディレクトリで実行）:
#   ./run_tests.sh                      # cases/*.tsv を全件実行
#   ./run_tests.sh cases/sample.tsv     # 指定ファイルのみ
#   ./run_tests.sh --filter 'S0[1-3]'   # ID が glob に一致するケースのみ
#   ./run_tests.sh --filter S01,S05     # カンマ区切りで複数指定（各要素は glob）
#   ./run_tests.sh --gdb                # gdb 経由で実行し、gdb_probe の入出力を証跡に保存する
#   CASE_TIMEOUT=120 ./run_tests.sh     # 1ケースの時間の上限を 120 秒にする（既定 60、0 で無制限）
#
# ケース表の形式（タブ区切り・UTF-8・LF。# で始まる行はコメント）:
#   id  case  exp_ret  exp_value
#   特殊値: <empty> = 空文字（case と exp_value）/ - = 照合しない（exp_value のみ）
#   タブ区切りの読み込みでは連続したタブが1つにまとまり空の列が消えるため、空文字は <empty> と書く。
#   id は全ケース表を通して一意にする（重複した行は実行せず「否」にする。証跡 <id>.log が上書きされるため）。
#
# 判定: 良 / 否
#   --gdb 時は、観測点（gdb_probe）で1回も止まらなかったケースも「否」にする。
#   1ケースが CASE_TIMEOUT 秒を超えたときも「否」（時間切れ）にする。
#
# 実行の約束:
#   ドライバと gdb の標準入力は /dev/null に切り離す。ドライバが標準入力を読んでも、
#   ケース表の続きの行を取り込まないため（切り離さないと、後続のケースが黙って飛ばされる）。
#
# 証跡: generated/evidence/<実行日時>/<id>.log（実行ごとに分離。過去の実行分は消さない）
#   同じ秒に2回実行したときは、2回目に _02 のような連番を付けて分ける。
#   各ログの先頭付近に入力（IN_*=）、続いて RET= / VALUE= を記録する。
#   --gdb 時は gdb_probe の観測点ごとに、GDB のネイティブ表示（p value）が入る。
#   最後に make_summary.sh（同じディレクトリにあれば）で、ケースごとの一覧 summary.html を作る。
#
# 終了コード: 0=全件 良 / 1=否あり / 2=準備不備（実行したケースが0件の場合を含む）
# 実行環境: Linux（g++ + gdb）。事前に make 済みであること。
# ============================================================
set -u

# ------------------------------------------------------------
# 対象ごとに変える設定（新しいテストを作るときは、ここだけを直す）
# この下の判定ロジックは直さない。
# ------------------------------------------------------------
BIN="./generated/libGdbSample"      # ドライバの実行ファイル
DRIVER_ARGS=(sample)                # ドライバへ渡す引数のうち、ケース名の前に付けるもの
                                    #   実行は: "$BIN" "${DRIVER_ARGS[@]}" <ケース名>
GENDIR="./generated"                # 生成物（証跡・結果）の置き場所（make_summary.sh の GENDIR も合わせる）
CASE_TIMEOUT="${CASE_TIMEOUT:-60}"  # 1ケースの時間の上限（秒）。0 で無制限。環境変数でも変えられる

# ------------------------------------------------------------
# 出力の約束（通常は変えない）
# ------------------------------------------------------------
CASE_COLS=4                         # ケース表の列数: id / case / exp_ret / exp_value

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$SCRIPT_DIR" || exit 1

EVIDENCE_ROOT="${GENDIR}/evidence"
USE_GDB=0
FILTER="*"
CASE_FILES=()

usage() {
  cat <<'USAGEEOF'
使い方:
  ./run_tests.sh                        cases/*.tsv を全件実行
  ./run_tests.sh cases/sample.tsv       指定ファイルのみ
  ./run_tests.sh --filter 'S0[1-3]'     ID が glob に一致するケースのみ
  ./run_tests.sh --filter S01,S05       カンマ区切りで複数指定（各要素は glob）
  ./run_tests.sh --gdb                  gdb 経由で実行し、gdb_probe の入出力を証跡に保存する
  CASE_TIMEOUT=120 ./run_tests.sh       1ケースの時間の上限を 120 秒にする（既定 60、0 で無制限）
終了コード: 0=全件 良 / 1=否あり / 2=準備不備（実行したケースが0件の場合を含む）
USAGEEOF
}

while [ $# -gt 0 ]; do
  case "$1" in
    --gdb)    USE_GDB=1 ;;
    --filter) FILTER="${2:-*}"; shift ;;
    -h|--help) usage; exit 0 ;;
    *) CASE_FILES+=("$1") ;;
  esac
  shift
done

if [ ${#CASE_FILES[@]} -eq 0 ]; then
  CASE_FILES=(cases/*.tsv)
fi

if [ ! -x "$BIN" ]; then
  echo "実行ファイルがありません: $BIN （先に make を実行してください）" >&2
  exit 2
fi
if [ "$USE_GDB" = "1" ] && ! command -v gdb >/dev/null 2>&1; then
  echo "gdb が見つかりません（--gdb は gdb が必要です）" >&2
  exit 2
fi
case "$CASE_TIMEOUT" in
  ''|*[!0-9]*)
    echo "CASE_TIMEOUT は 0 以上の整数（秒）で指定してください: '${CASE_TIMEOUT}'" >&2
    exit 2 ;;
esac
HAS_TIMEOUT=0
if command -v timeout >/dev/null 2>&1; then
  HAS_TIMEOUT=1
elif [ "$CASE_TIMEOUT" != "0" ]; then
  echo "timeout コマンドが無いため、1ケースの時間の上限は付けません" >&2
fi

# 実行日時のディレクトリを作る。同じ秒に2回実行したときは _02, _03 ... を付けて分ける
STAMP="$(date +%Y%m%d_%H%M%S)"
mkdir -p "$EVIDENCE_ROOT"
RUN_ID="$STAMP"
run_no=1
until mkdir "${EVIDENCE_ROOT}/${RUN_ID}" 2>/dev/null; do
  run_no=$((run_no + 1))
  if [ "$run_no" -gt 99 ]; then
    echo "証跡のディレクトリを作れません: ${EVIDENCE_ROOT}/${STAMP}" >&2
    exit 2
  fi
  RUN_ID="$(printf '%s_%02d' "$STAMP" "$run_no")"
done
EVIDENCE_DIR="${EVIDENCE_ROOT}/${RUN_ID}"
RESULT_FILE="${GENDIR}/result_${RUN_ID}.tsv"
printf 'id\t結果\t詳細\n' > "$RESULT_FILE"

# gdb 実行用スクリプト（対象非依存の汎用形。gdb_probe の value を丸ごと出力）
GDB_SCRIPT="${GENDIR}/probe.gdb"
if [ "$USE_GDB" = "1" ]; then
  cat > "$GDB_SCRIPT" <<'GDBEOF'
set pagination off
set confirm off
set breakpoint pending on
set print elements 0
set print repeats 0
set print pretty on
set print symbol-filename off
set unwindonsignal on

# 汎用観測点マーカー gdb_probe(label, value) で停止し、value を
# GDB のネイティブ表示で丸ごと出力する。対象に依存しない。
# gdb_probe はテンプレートのため実体名は gdb_probe<T>(char const*, T const&)。
# プレーン名の break では張れないので、正規表現で全インスタンスに張れる rbreak を使う。
rbreak ^gdb_probe
commands
  silent
  printf "\n[GDB] === probe: %s ===\n", label
  printf "(gdb) p value\n"
  p value
  continue
end
run
GDBEOF
fi

PASS=0
FAIL=0
MISSING_CASE_FILES=0
declare -A SEEN_IDS=()   # 実行済みのケース ID（複数のケース表をまたいで重複を検出する）

# <empty> を空文字へ変換する
decode() {
  if [ "$1" = "<empty>" ]; then printf ''; else printf '%s' "$1"; fi
}

# --filter の判定。カンマ区切りで複数のパターン（bash の glob）を指定できる。
# 例: --filter S01,S05  /  --filter 'S0[1-3],X*'
match_filter() {
  local id="$1" pat
  local -a pats
  IFS=',' read -r -a pats <<< "$FILTER"
  for pat in "${pats[@]}"; do
    # shellcheck disable=SC2053
    [[ "$id" == $pat ]] && return 0
  done
  return 1
}

# コマンドを標準入力なしで実行する。CASE_TIMEOUT 秒を超えたら止める（時間切れは 124 か 137）。
# 標準入力を /dev/null にするのは、ケース表を読んでいるループの標準入力をコマンドが受け継いで、
# 後続のケースの行を食べてしまうのを防ぐため。
run_limited() {
  if [ "$HAS_TIMEOUT" = "1" ] && [ "$CASE_TIMEOUT" != "0" ]; then
    timeout -k 5 "$CASE_TIMEOUT" "$@" < /dev/null
  else
    "$@" < /dev/null
  fi
}

# run_case <id> <exp_ret> <exp_value> <driver args...>
run_case() {
  local id="$1" exp_ret="$2" exp_val="$3"
  shift 3
  local log_file="${EVIDENCE_DIR}/${id}.log"
  local ret value rc detail="" ok=1 timed_out=0

  # コマンド置換を使うと NUL バイトが欠落するため、証跡ログへ直接リダイレクトする
  if [ "$USE_GDB" = "1" ]; then
    run_limited gdb -q -batch -x "$GDB_SCRIPT" --args "$BIN" "$@" > "$log_file" 2>&1
    rc=$?
  else
    run_limited "$BIN" "$@" > "$log_file" 2>&1
    rc=$?
  fi

  if [ "$rc" -eq 124 ] || [ "$rc" -eq 137 ]; then
    timed_out=1
    ok=0; detail="${detail}時間切れ(${CASE_TIMEOUT}秒); "
  fi

  # 非 UTF-8 / NUL を含む出力でもバイナリ扱いさせないため -a でログファイルを直接参照する
  ret="$(grep -a -m1 '^RET=' "$log_file" | sed 's/^RET=//')"
  value="$(grep -a -m1 '^VALUE=' "$log_file" | sed 's/^VALUE=//')"

  # 時間切れのときは、途中までの出力と期待値の食い違いを並べない（原因は時間切れ）
  if [ "$timed_out" = "0" ]; then
    if [ "$ret" != "$exp_ret" ]; then
      ok=0; detail="${detail}戻り値 期待[${exp_ret}] 実際[${ret}]; "
    fi
    if [ "$exp_val" != "-" ] && [ "$value" != "$exp_val" ]; then
      ok=0; detail="${detail}出力値 期待[${exp_val}] 実際[${value}]; "
    fi
    # rbreak が張れない・最適化で観測点が消えた等で、証跡が空のまま「良」にしない
    if [ "$USE_GDB" = "1" ] && ! grep -a -q '^\[GDB\] === probe: ' "$log_file"; then
      ok=0; detail="${detail}観測点(gdb_probe)で停止していない; "
    fi
  fi

  if [ "$ok" = "1" ]; then
    record_result "$id" 良 "$detail"
  else
    record_result "$id" 否 "$detail"
  fi
}

# record_result <id> <良|否> <詳細>: 画面と結果ファイルの両方へ記録し、件数を数える
record_result() {
  if [ "$2" = "良" ]; then
    PASS=$((PASS + 1))
  else
    FAIL=$((FAIL + 1))
  fi
  printf '%-6s %s  %s\n' "$1" "$2" "$3"
  printf '%s\t%s\t%s\n' "$1" "$2" "$3" >> "$RESULT_FILE"
}

for cf in "${CASE_FILES[@]}"; do
  if [ ! -f "$cf" ]; then
    echo "ケース表が見つかりません: $cf" >&2
    MISSING_CASE_FILES=$((MISSING_CASE_FILES + 1))
    continue
  fi
  echo "===== $cf ====="
  while IFS= read -r line || [ -n "$line" ]; do
    line="${line%$'\r'}"
    case "$line" in
      ""|"#"*) continue ;;
    esac
    IFS=$'\t' read -r -a f <<< "$line"
    id="${f[0]:-}"
    match_filter "$id" || continue
    if [ -z "$id" ]; then
      record_result "(空)" 否 "ID なし"
      continue
    fi
    # 同じ ID を実行すると、先のケースの証跡 <id>.log が上書きされるため、実行しない
    if [ -n "${SEEN_IDS[$id]+x}" ]; then
      record_result "$id" 否 "ID 重複（先のケースの証跡を残すため実行しない）"
      continue
    fi
    SEEN_IDS["$id"]=1
    if [ ${#f[@]} -ne "$CASE_COLS" ]; then
      record_result "$id" 否 "列数不正(${CASE_COLS}列必要、実際${#f[@]}列)"
      continue
    fi
    run_case "$id" "${f[2]}" "$(decode "${f[3]}")" ${DRIVER_ARGS[@]+"${DRIVER_ARGS[@]}"} "$(decode "${f[1]}")"
  done < "$cf"
done

echo "-----------------------------------------"
echo "良=${PASS} 否=${FAIL}  結果: ${RESULT_FILE}  証跡: ${EVIDENCE_DIR}/"
if [ -f "${SCRIPT_DIR}/make_summary.sh" ]; then
  bash "${SCRIPT_DIR}/make_summary.sh" "$EVIDENCE_DIR" || echo "一覧（summary.html）を作れませんでした" >&2
fi
if [ "$MISSING_CASE_FILES" -gt 0 ]; then
  echo "見つからなかったケース表が ${MISSING_CASE_FILES} 件あります" >&2
  exit 2
fi
if [ $((PASS + FAIL)) -eq 0 ]; then
  echo "実行したケースがありません（--filter '${FILTER}' とケース表を確認してください）" >&2
  exit 2
fi
if [ "$FAIL" -ne 0 ]; then
  exit 1
fi
exit 0
