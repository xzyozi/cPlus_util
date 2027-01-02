#!/bin/bash
# ============================================================
# libGdb: 1回の実行分の証跡を、ケースごとの一覧（HTML）にまとめる
#
# 使い方（このディレクトリで実行）:
#   ./make_summary.sh                                   # 最新の実行分
#   ./make_summary.sh generated/evidence/<実行日時>      # 指定した実行分
#
# 入力: generated/evidence/<実行日時>/<id>.log と generated/result_<実行日時>.tsv
# 出力: generated/evidence/<実行日時>/summary.html
#   列: ID / 判定 / 詳細 / 入力（IN_*=）/ 戻り値（RET=）/ 出力値（VALUE=）/ GDB の観測点
#   行の順番は結果ファイル（result_<実行日時>.tsv）と同じ。
#   ブラウザで開いて表を選択し、Excel（単体試験成績書）へ貼り付けて使う。
#   セル内の改行は、Excel に貼り付けても同じセルの中に収まる。
#
# run_tests.sh は実行の最後にこのスクリプトを呼ぶ（このファイルがあれば）。
# 判定はしない（判定は run_tests.sh の結果ファイルをそのまま載せる）。
#
# 終了コード: 0=作成した / 2=証跡または結果ファイルがない
# ============================================================
set -u

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$SCRIPT_DIR" || exit 1

GENDIR="./generated"
EVIDENCE_ROOT="${GENDIR}/evidence"

if [ $# -ge 1 ]; then
  EVIDENCE_DIR="${1%/}"
else
  EVIDENCE_DIR="$(ls -1d "${EVIDENCE_ROOT}"/*/ 2>/dev/null | tail -n 1)"
  EVIDENCE_DIR="${EVIDENCE_DIR%/}"
fi
if [ -z "$EVIDENCE_DIR" ] || [ ! -d "$EVIDENCE_DIR" ]; then
  echo "証跡のディレクトリがありません: ${EVIDENCE_DIR:-${EVIDENCE_ROOT}/<実行日時>}" >&2
  exit 2
fi
STAMP="$(basename "$EVIDENCE_DIR")"
RESULT_FILE="${GENDIR}/result_${STAMP}.tsv"
if [ ! -f "$RESULT_FILE" ]; then
  echo "結果ファイルがありません: $RESULT_FILE" >&2
  exit 2
fi
OUT="${EVIDENCE_DIR}/summary.html"

# Excel に貼り付けたとき、改行を同じセルの中に収める
BR='<br style="mso-data-placement:same-cell">'

escape_html() {
  sed -e 's/&/\&amp;/g' -e 's/</\&lt;/g' -e 's/>/\&gt;/g' -e 's/"/\&quot;/g'
}

# 標準入力の行を BR でつないで1つのセルにする
join_lines() {
  escape_html | awk -v br="$BR" 'NR > 1 { printf "%s", br } { printf "%s", $0 }'
}

# GDB の観測点の部分だけを取り出す（ドライバの出力と GDB の定型行は除く）
gdb_part() {
  awk '
    /^\[GDB\] === probe: / { started = 1 }
    !started { next }
    /^(IN_|RET=|VALUE=)/ || /^\[Inferior / || /^\(gdb\) p value$/ || /^[[:space:]]*$/ { next }
    { print }
  ' "$1"
}

{
  cat <<HTMLEOF
<!DOCTYPE html>
<html lang="ja">
<head>
<meta charset="UTF-8">
<title>libGdb 証跡一覧 ${STAMP}</title>
<style>
body { font-family: "Yu Gothic UI", "Meiryo", sans-serif; margin: 20px; }
table { border-collapse: collapse; font-size: 13px; }
th, td { border: 1px solid #999; padding: 4px 8px; vertical-align: top; text-align: left; }
th { background: #e8eef8; }
td.code { font-family: Consolas, "MS Gothic", monospace; white-space: pre-wrap; }
td.ng { background: #fdecea; font-weight: bold; }
</style>
</head>
<body>
<h1>libGdb 証跡一覧</h1>
<p>実行日時: ${STAMP} ／ 結果ファイル: $(basename "$RESULT_FILE") ／ 証跡: ${EVIDENCE_DIR#./}/</p>
<table>
<tr><th>ID</th><th>判定</th><th>詳細</th><th>入力</th><th>戻り値</th><th>出力値</th><th>GDB の観測点</th></tr>
HTMLEOF

  # 1行目は見出し
  tail -n +2 "$RESULT_FILE" | while IFS=$'\t' read -r id result detail; do
    [ -n "$id" ] || continue
    log="${EVIDENCE_DIR}/${id}.log"
    inputs="" ret="" value="" probes="（ログなし）"
    case "$detail" in
      *"ID 重複"*)
        probes="（実行せず）"
        ;;
      *)
        if [ -f "$log" ]; then
          inputs="$(grep -a '^IN_' "$log" | join_lines)"
          ret="$(grep -a -m1 '^RET=' "$log" | sed 's/^RET=//' | join_lines)"
          value="$(grep -a -m1 '^VALUE=' "$log" | sed 's/^VALUE=//' | join_lines)"
          if grep -a -q '^\[GDB\] === probe: ' "$log"; then
            probes="$(gdb_part "$log" | join_lines)"
          else
            probes="（--gdb なしの実行）"
          fi
        fi
        ;;
    esac
    cls=""
    [ "$result" = "良" ] || cls=' class="ng"'
    printf '<tr><td>%s</td><td%s>%s</td><td>%s</td><td class="code">%s</td><td>%s</td><td>%s</td><td class="code">%s</td></tr>\n' \
      "$(printf '%s' "$id" | join_lines)" "$cls" "$(printf '%s' "$result" | join_lines)" \
      "$(printf '%s' "$detail" | join_lines)" "$inputs" "$ret" "$value" "$probes"
  done

  cat <<'HTMLEOF'
</table>
</body>
</html>
HTMLEOF
} > "$OUT"

echo "一覧: $OUT"
