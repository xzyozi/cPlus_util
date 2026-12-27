/*
 * trialJson11 ドライバ
 * json11::Json::parse() を1ケースずつ実行し、結果を標準出力へ出す。
 * ケースは run_tests.sh が、ケース表（cases 配下の *.tsv）から1ケースずつ別プロセスで起動する。
 *
 *   trialJson11Sample parse <case>
 *
 *   case:
 *     basic: null | bool_true | bool_false | number_int | number_float | string |
 *            array | object | nested | empty_object | empty_array | whitespace
 *     edge : empty_input | broken_object | broken_array | trailing_garbage |
 *            trailing_second_value | unterminated_string | leading_zero |
 *            invalid_escape | depth_exceeded | comments_rejected_in_standard | stdin
 *
 * 標準出力（run_tests.sh が合否判定と証跡に使う）:
 *   IN_CASE=<ケース名>
 *   IN_INPUT=<入力JSON（制御文字はエスケープ表示）>
 *   RET=NML|ERR
 *   VALUE=type=<Json型>,dump=<serialize結果>   (NML 時)
 *   VALUE=type=<Json型>,err=<エラーメッセージ> (ERR 時)
 *
 * 終了コード: 0=NML、1=ERR、2=引数不正
 *
 * 注意:
 *   - 異常終了・引数不正のときは RET= を出力しない。
 *   - gdb_probe で始まる名前の関数をこのファイルに定義しない。
 *   - stdin ケースは std::cin から全量を読み込んでパースする。
 *     run_tests.sh 経由では標準入力が /dev/null に切り離されるため空入力（ERR）となり、
 *     手動でパイプすると任意の JSON をパースできる。
 */
#include <cstring>
#include <iostream>
#include <iterator>
#include <string>

#include "json11.hpp"
#include "libGdb/gdb_probe.hpp" // libGdb/libGdb/gdb_probe.hpp のコピー（編集禁止）

namespace {

const char *jsonTypeName(json11::Json::Type type) {
  switch (type) {
    case json11::Json::NUL:
      return "null";
    case json11::Json::NUMBER:
      return "number";
    case json11::Json::BOOL:
      return "bool";
    case json11::Json::STRING:
      return "string";
    case json11::Json::ARRAY:
      return "array";
    case json11::Json::OBJECT:
      return "object";
  }
  return "unknown";
}

std::string escapeForLog(const std::string &src) {
  std::string out;
  out.reserve(src.size());
  for (size_t i = 0; i < src.size(); ++i) {
    const char ch = src[i];
    if (ch == '\r') {
      out += "\\r";
    } else if (ch == '\n') {
      out += "\\n";
    } else if (ch == '\t') {
      out += "\\t";
    } else {
      out += ch;
    }
  }
  return out;
}

std::string readStdinAll() {
  return std::string(std::istreambuf_iterator<char>(std::cin),
                     std::istreambuf_iterator<char>());
}

void printUsage(const char *prog) {
  std::cerr << "使い方:\n"
            << "  " << prog << " parse <case>\n"
            << "出力: RET=NML|ERR / VALUE=type=<型>,(dump=<JSON>|err=<理由>)\n"
            << "終了コード: 0=NML 1=ERR 2=引数不正\n";
}

// ケースに対応する入力文字列を用意する。未知のケースは false。
bool buildCaseInput(const std::string &name, std::string &input) {
  // basic cases（正常系）
  if (name == "null") {
    input = "null";
  } else if (name == "bool_true") {
    input = "true";
  } else if (name == "bool_false") {
    input = "false";
  } else if (name == "number_int") {
    input = "42";
  } else if (name == "number_float") {
    input = "-3.25";
  } else if (name == "string") {
    input = "\"hello\\nworld\"";
  } else if (name == "array") {
    input = "[1,\"two\",true,null]";
  } else if (name == "object") {
    input = "{\"b\":\"ok\",\"a\":1}";
  } else if (name == "nested") {
    input = "{\"meta\":{\"ok\":true},\"items\":[{\"id\":1},{\"id\":2}]}";
  } else if (name == "empty_object") {
    input = "{}";
  } else if (name == "empty_array") {
    input = "[]";
  } else if (name == "whitespace") {
    input = "  \t\n{ \"k\" : 1 }\r\n";
  // edge cases（異常系・境界・標準入力）
  } else if (name == "empty_input") {
    input = "";
  } else if (name == "broken_object") {
    input = "{\"a\"}";
  } else if (name == "broken_array") {
    input = "[1 2]";
  } else if (name == "trailing_garbage") {
    input = "{\"a\":1}x";
  } else if (name == "trailing_second_value") {
    input = "{}[]";
  } else if (name == "unterminated_string") {
    input = "\"abc";
  } else if (name == "leading_zero") {
    input = "01";
  } else if (name == "invalid_escape") {
    input = "\"\\q\"";
  } else if (name == "depth_exceeded") {
    // json11::max_depth は 200（depth > 200 でエラー）
    input = std::string(202, '[') + std::string(202, ']');
  } else if (name == "comments_rejected_in_standard") {
    input = "/* c */ {\"a\":1}";
  } else if (name == "stdin") {
    input = readStdinAll();
  } else {
    return false;
  }
  return true;
}

} // namespace

int main(int argc, char **argv) {
  if (argc == 2 && std::strcmp(argv[1], "-h") == 0) {
    printUsage(argv[0]);
    return 0;
  }
  if (argc != 3 || std::strcmp(argv[1], "parse") != 0) {
    printUsage(argv[0]);
    return 2;
  }

  const std::string caseName = argv[2];
  std::string input;
  if (!buildCaseInput(caseName, input)) {
    printUsage(argv[0]);
    return 2;
  }

  /* 入力の証跡（gdb 経由でない通常実行でも evidence に残す） */
  std::cout << "IN_CASE=" << caseName << std::endl;
  std::cout << "IN_INPUT=" << escapeForLog(input) << std::endl;

  std::string err;
  gdb_probe("input", input);
  const json11::Json parsed = json11::Json::parse(input, err);
  const std::string typeName = jsonTypeName(parsed.type());
  const std::string dumped = parsed.dump();

  gdb_probe("parsed_json", parsed);
  gdb_probe("parsed_type", typeName);
  gdb_probe("parsed_dump", dumped);
  gdb_probe("parse_err", err);

  const bool ok = err.empty();
  std::cout << "RET=" << (ok ? "NML" : "ERR") << std::endl;
  if (ok) {
    std::cout << "VALUE=type=" << typeName << ",dump=" << dumped << std::endl;
  } else {
    std::cout << "VALUE=type=" << typeName << ",err=" << err << std::endl;
  }
  return ok ? 0 : 1;
}
