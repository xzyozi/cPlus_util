/*
 * trialJson11 ドライバ
 * dropbox/json11（json11.hpp / json11.cpp）の公開APIを1ケースずつ実行し、結果を標準出力へ出す。
 * ケースは run_tests.sh が、cases 配下の TSV から1ケースずつ別プロセスで起動する。
 *
 *   trialJson11Sample json11 <case>
 *
 * 標準出力（run_tests.sh が合否判定と証跡に使う）:
 *   IN_CASE=<ケース名>
 *   IN_DESC=<入力概要>
 *   RET=NML|ERR
 *   VALUE=<結果の単一行表現>
 *
 * 終了コード: 0=NML、1=ERR、2=引数不正（RET= を出力しない）
 */
#include <cmath>
#include <cstring>
#include <iostream>
#include <iterator>
#include <limits>
#include <list>
#include <map>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "json11.hpp"
#include "libGdb/gdb_probe.hpp"

namespace {

using json11::Json;
using json11::JsonParse;

struct CustomPoint {
  int x;
  int y;
  Json to_json() const {
    return Json::object{{"x", x}, {"y", y}};
  }
};

struct CaseResult {
  bool ok;
  std::string desc;
  std::string value;
  std::string err;
  std::string dump;
  std::string typeName;
};

const char *typeToString(Json::Type t) {
  switch (t) {
    case Json::NUL:    return "NUL";
    case Json::NUMBER: return "NUMBER";
    case Json::BOOL:   return "BOOL";
    case Json::STRING: return "STRING";
    case Json::ARRAY:  return "ARRAY";
    case Json::OBJECT: return "OBJECT";
  }
  return "UNKNOWN";
}

// 出力行にタブや改行が混入しないよう制御文字をエスケープする
std::string sanitizeForLine(const std::string &s) {
  std::string out;
  out.reserve(s.size());
  for (size_t i = 0; i < s.size(); ++i) {
    const unsigned char c = static_cast<unsigned char>(s[i]);
    if (c == '\n') {
      out += "\\n";
    } else if (c == '\r') {
      out += "\\r";
    } else if (c == '\t') {
      out += "\\t";
    } else if (c < 0x20u) {
      out += "?";
    } else {
      out += static_cast<char>(c);
    }
  }
  return out;
}

std::string boolStr(bool b) {
  return b ? "true" : "false";
}

CaseResult runParseCase(const std::string &input,
                        JsonParse strategy = JsonParse::STANDARD,
                        const std::string &descOverride = "") {
  CaseResult r;
  r.desc = descOverride.empty() ? sanitizeForLine(input) : descOverride;
  gdb_probe("parse_input", r.desc);
  Json j = Json::parse(input, r.err, strategy);
  r.typeName = typeToString(j.type());
  r.dump = j.dump();
  gdb_probe("parsed_type", r.typeName);
  gdb_probe("parsed_dump", r.dump);
  gdb_probe("parse_err", r.err);
  if (r.err.empty()) {
    r.ok = true;
    r.value = "type=" + r.typeName + ",dump=" + sanitizeForLine(r.dump);
  } else {
    r.ok = false;
    r.value = "err=" + sanitizeForLine(r.err);
  }
  return r;
}

CaseResult runParseCStrCase(const char *input, const std::string &desc) {
  CaseResult r;
  r.desc = desc;
  gdb_probe("parse_cstr_desc", r.desc);
  Json j = Json::parse(input, r.err);
  r.typeName = typeToString(j.type());
  r.dump = j.dump();
  gdb_probe("parsed_dump", r.dump);
  gdb_probe("parse_err", r.err);
  if (r.err.empty()) {
    r.ok = true;
    r.value = "type=" + r.typeName + ",dump=" + sanitizeForLine(r.dump);
  } else {
    r.ok = false;
    r.value = "err=" + sanitizeForLine(r.err);
  }
  return r;
}

CaseResult runParseMultiCase(const std::string &input,
                             JsonParse strategy,
                             bool withStopPos,
                             const std::string &desc) {
  CaseResult r;
  r.desc = desc;
  gdb_probe("parse_multi_input", r.desc);
  std::vector<Json> items;
  std::string::size_type stopPos = 0;
  if (withStopPos) {
    items = Json::parse_multi(input, stopPos, r.err, strategy);
  } else {
    items = Json::parse_multi(input, r.err, strategy);
  }
  std::string joined = "[";
  for (size_t i = 0; i < items.size(); ++i) {
    if (i > 0) {
      joined += "|";
    }
    joined += items[i].dump();
  }
  joined += "]";
  r.dump = joined;
  gdb_probe("multi_count", items.size());
  gdb_probe("multi_stop_pos", stopPos);
  gdb_probe("multi_dump", r.dump);
  gdb_probe("multi_err", r.err);

  if (r.err.empty()) {
    r.ok = true;
    r.value = "count=" + std::to_string(items.size()) + ",items=" + sanitizeForLine(joined);
    if (withStopPos) {
      r.value += ",stop=" + std::to_string(stopPos);
    }
  } else {
    r.ok = false;
    r.value = "count=" + std::to_string(items.size()) + ",stop=" + std::to_string(stopPos)
              + ",err=" + sanitizeForLine(r.err);
  }
  return r;
}

bool dispatchCase(const std::string &name, CaseResult &r) {
  // ---------------- parse.tsv: 基本パース・コメント・parse_multi・標準入力 ----------------
  if (name == "parse_null") {
    r = runParseCase("null");
    return true;
  }
  if (name == "parse_true") {
    r = runParseCase("true");
    return true;
  }
  if (name == "parse_false") {
    r = runParseCase("false");
    return true;
  }
  if (name == "parse_int") {
    r = runParseCase("42");
    return true;
  }
  if (name == "parse_double") {
    r = runParseCase("3.14");
    return true;
  }
  if (name == "parse_string") {
    r = runParseCase("\"hello json11\"");
    return true;
  }
  if (name == "parse_array_empty") {
    r = runParseCase("[]");
    return true;
  }
  if (name == "parse_array_multi") {
    r = runParseCase("[1, \"two\", true, null, [3]]");
    return true;
  }
  if (name == "parse_object_empty") {
    r = runParseCase("{}");
    return true;
  }
  if (name == "parse_object_multi") {
    r = runParseCase(" \t\r\n { \"a\" : 1 , \"b\" : [true, false] } \r\n ");
    return true;
  }
  if (name == "parse_comment_inline") {
    const std::string src = "// leading comment\n{\"k\": // inline\n 123} // tail";
    r = runParseCase(src, JsonParse::COMMENTS, "inline_comments");
    return true;
  }
  if (name == "parse_comment_block") {
    const std::string src = "/* head */ /* second */ {\"k\": /* mid */ \"v\"} /* tail */";
    r = runParseCase(src, JsonParse::COMMENTS, "block_comments");
    return true;
  }
  if (name == "parse_comment_std_reject") {
    r = runParseCase("// nope\n1", JsonParse::STANDARD, "comment_in_standard_mode");
    return true;
  }
  if (name == "parse_multi_basic") {
    r = runParseMultiCase("1 2 {\"a\":true} [3,4]", JsonParse::STANDARD, true, "multi_basic");
    return true;
  }
  if (name == "parse_multi_no_stop") {
    r = runParseMultiCase("true false null", JsonParse::STANDARD, false, "multi_no_stop");
    return true;
  }
  if (name == "parse_multi_partial_err") {
    r = runParseMultiCase("10 20 invalid", JsonParse::STANDARD, true, "multi_partial_err");
    return true;
  }
  if (name == "parse_multi_comment_err") {
    r = runParseMultiCase("10 /*", JsonParse::COMMENTS, true, "multi_comment_err");
    return true;
  }
  if (name == "parse_multi_empty") {
    r = runParseMultiCase("", JsonParse::STANDARD, true, "multi_empty");
    return true;
  }
  if (name == "parse_empty") {
    r = runParseCase("", JsonParse::STANDARD, "<empty_input>");
    return true;
  }
  if (name == "parse_whitespace_only") {
    r = runParseCase(" \t\r\n ", JsonParse::STANDARD, "whitespace_only");
    return true;
  }
  if (name == "parse_trailing_garbage") {
    r = runParseCase("123 abc");
    return true;
  }
  if (name == "parse_trailing_comment_err") {
    r = runParseCase("123 /*", JsonParse::COMMENTS, "trailing_comment_err");
    return true;
  }
  if (name == "parse_obj_missing_quote") {
    r = runParseCase("{1: 2}");
    return true;
  }
  if (name == "parse_obj_bad_key") {
    r = runParseCase("{\"\\x\": 1}");
    return true;
  }
  if (name == "parse_obj_missing_colon") {
    r = runParseCase("{\"a\" 1}");
    return true;
  }
  if (name == "parse_obj_bad_value") {
    r = runParseCase("{\"a\": }");
    return true;
  }
  if (name == "parse_obj_missing_comma") {
    r = runParseCase("{\"a\": 1 \"b\": 2}");
    return true;
  }
  if (name == "parse_arr_bad_elem") {
    r = runParseCase("[}]");
    return true;
  }
  if (name == "parse_arr_missing_comma") {
    r = runParseCase("[1 2]");
    return true;
  }
  if (name == "parse_bad_true") {
    r = runParseCase("truX");
    return true;
  }
  if (name == "parse_bad_false") {
    r = runParseCase("fals");
    return true;
  }
  if (name == "parse_bad_null") {
    r = runParseCase("nul");
    return true;
  }
  if (name == "parse_unexpected_char") {
    r = runParseCase("@");
    return true;
  }
  if (name == "parse_stdin") {
    const std::string input((std::istreambuf_iterator<char>(std::cin)),
                            std::istreambuf_iterator<char>());
    r = runParseCase(input, JsonParse::STANDARD, "stdin");
    return true;
  }

  // ---------------- api.tsv: 構築・非有限数・取得・添字・比較・has_shape ----------------
  if (name == "api_ctors_basic") {
    std::string movedStr = "moved_s";
    Json::array arrCopy{1, 2};
    Json::array arrMove{3, 4};
    Json::object objCopy{{"k", "v"}};
    Json::object objMove{{"m", 9}};

    Json jDefault;
    Json jNullptr(nullptr);
    Json jBoolT(true);
    Json jBoolF(false);
    Json jInt(7);
    Json jDbl(2.5);
    std::string s = "copy_s";
    Json jStrCopy(s);
    Json jStrMove(std::move(movedStr));
    Json jCStr("cstr");
    Json jArrCopy(arrCopy);
    Json jArrMove(std::move(arrMove));
    Json jObjCopy(objCopy);
    Json jObjMove(std::move(objMove));

    Json bundle = Json::array{
      jDefault, jNullptr, jBoolT, jBoolF, jInt, jDbl,
      jStrCopy, jStrMove, jCStr, jArrCopy, jArrMove, jObjCopy, jObjMove
    };
    r.desc = "all_basic_ctors";
    r.dump = bundle.dump();
    gdb_probe("api_bundle", r.dump);
    r.ok = true;
    r.value = "dump=" + r.dump;
    return true;
  }
  if (name == "api_ctors_implicit") {
    CustomPoint pt{3, 4};
    Json jCustom(pt);

    std::unordered_map<std::string, int> umap;
    umap["a"] = 10;
    Json jMap(umap);

    std::list<int> lst{5, 6};
    Json jVec(lst);

    Json bundle = Json::object{{"custom", jCustom}, {"map", jMap}, {"vec", jVec}};
    r.desc = "implicit_to_json_map_vec";
    r.dump = bundle.dump();
    gdb_probe("api_implicit", r.dump);
    r.ok = true;
    r.value = "dump=" + r.dump;
    return true;
  }
  if (name == "api_nonfinite") {
    const double nanVal = std::numeric_limits<double>::quiet_NaN();
    const double infVal = std::numeric_limits<double>::infinity();
    const double ninfVal = -std::numeric_limits<double>::infinity();
    Json arr = Json::array{Json(nanVal), Json(infVal), Json(ninfVal)};
    r.desc = "nan_inf_neginf";
    r.dump = arr.dump();
    gdb_probe("api_nonfinite", r.dump);
    r.ok = (r.dump == "[null, null, null]");
    r.value = "dump=" + r.dump;
    return true;
  }
  if (name == "api_accessors_valid") {
    Json jNull;
    Json jNum(42);
    Json jDbl(3.75);
    Json jBool(true);
    Json jStr("abc");
    Json jArr = Json::array{10, 20};
    Json jObj = Json::object{{"x", "ok"}};

    const bool flags = jNull.is_null() && jNum.is_number() && jBool.is_bool()
                       && jStr.is_string() && jArr.is_array() && jObj.is_object();
    std::string dumpOut;
    jObj.dump(dumpOut);

    r.desc = "valid_accessors";
    r.dump = dumpOut;
    gdb_probe("api_flags", flags);
    gdb_probe("api_dump_out", r.dump);
    r.ok = flags && jNum.int_value() == 42 && jDbl.int_value() == 3
           && jDbl.number_value() == 3.75 && jNum.number_value() == 42.0
           && jBool.bool_value() && jStr.string_value() == "abc"
           && jArr.array_items().size() == 2 && jObj.object_items().size() == 1;
    r.value = "flags=" + boolStr(flags) + ",int=" + std::to_string(jNum.int_value())
              + ",dint=" + std::to_string(jDbl.int_value())
              + ",str=" + jStr.string_value()
              + ",arr=" + std::to_string(jArr.array_items().size())
              + ",obj=" + std::to_string(jObj.object_items().size());
    return true;
  }
  if (name == "api_accessors_defaults") {
    Json jNull;
    const bool okDef = (jNull.number_value() == 0.0)
                       && (jNull.int_value() == 0)
                       && (!jNull.bool_value())
                       && jNull.string_value().empty()
                       && jNull.array_items().empty()
                       && jNull.object_items().empty()
                       && jNull[static_cast<size_t>(0)].is_null()
                       && jNull[std::string("k")].is_null();
    r.desc = "wrong_type_accessor_defaults";
    gdb_probe("api_defaults_ok", okDef);
    r.ok = okDef;
    r.value = "defaults_ok=" + boolStr(okDef);
    return true;
  }
  if (name == "api_index_ops") {
    Json jArr = Json::array{"first", "second"};
    Json jObj = Json::object{{"present", 99}};
    const bool okIdx = (jArr[static_cast<size_t>(0)].string_value() == "first")
                       && (jArr[static_cast<size_t>(1)].string_value() == "second")
                       && jArr[static_cast<size_t>(2)].is_null()
                       && (jObj[std::string("present")].int_value() == 99)
                       && jObj[std::string("missing")].is_null();
    r.desc = "operator_bracket_in_out";
    gdb_probe("api_idx_ok", okIdx);
    r.ok = okIdx;
    r.value = "in_arr=" + jArr[static_cast<size_t>(1)].string_value()
              + ",oob_null=" + boolStr(jArr[static_cast<size_t>(2)].is_null())
              + ",found=" + std::to_string(jObj[std::string("present")].int_value())
              + ",miss_null=" + boolStr(jObj[std::string("missing")].is_null());
    return true;
  }
  if (name == "api_comparisons") {
    Json jNull;
    Json jInt1(1);
    Json jInt2(2);
    Json jDbl1(1.0);
    Json jDbl2(2.5);
    Json jFalse(false);
    Json jTrue(true);
    Json jStrA("a");
    Json jStrB("b");
    Json jArr1 = Json::array{1};
    Json jArr2 = Json::array{2};
    Json jObj1 = Json::object{{"a", 1}};
    Json jObj2 = Json::object{{"a", 2}};

    const bool okCmp = (jInt1 == jInt1) && !(jInt1 < jInt1)
                       && (jInt1 == jDbl1) && (jDbl1 == jInt1)
                       && (jInt1 != jInt2) && (jInt1 < jInt2)
                       && (jInt1 < jDbl2) && (jDbl1 < jInt2)
                       && (jDbl1 <= jDbl2) && (jDbl2 > jDbl1) && (jDbl2 >= jDbl1)
                       && (jFalse != jTrue) && (jFalse < jTrue)
                       && (jStrA != jStrB) && (jStrA < jStrB)
                       && (jArr1 != jArr2) && (jArr1 < jArr2)
                       && (jObj1 != jObj2) && (jObj1 < jObj2)
                       && (jNull != jInt1) && (jNull < jInt1)
                       && (jInt1 < jFalse) && (jFalse < jStrA)
                       && (jStrA < jArr1) && (jArr1 < jObj1);
    r.desc = "all_comparisons";
    gdb_probe("api_cmp_ok", okCmp);
    r.ok = okCmp;
    r.value = "cmp_ok=" + boolStr(okCmp);
    return true;
  }
  if (name == "api_has_shape_ok") {
    Json j = Json::object{{"id", 1}, {"name", "alice"}, {"active", true}};
    const bool ok = j.has_shape({{"id", Json::NUMBER}, {"name", Json::STRING}, {"active", Json::BOOL}}, r.err);
    r.desc = "has_shape_valid";
    gdb_probe("shape_ok", ok);
    r.ok = ok;
    r.value = "shape=" + boolStr(ok);
    return true;
  }
  if (name == "api_has_shape_not_obj") {
    Json j = Json::array{1, 2};
    const bool ok = j.has_shape({{"id", Json::NUMBER}}, r.err);
    r.desc = "has_shape_non_object";
    gdb_probe("shape_err", r.err);
    r.ok = ok;
    r.value = "err=" + sanitizeForLine(r.err);
    return true;
  }
  if (name == "api_has_shape_missing") {
    Json j = Json::object{{"id", 1}};
    const bool ok = j.has_shape({{"id", Json::NUMBER}, {"name", Json::STRING}}, r.err);
    r.desc = "has_shape_missing_key";
    gdb_probe("shape_err", r.err);
    r.ok = ok;
    r.value = "err=" + sanitizeForLine(r.err);
    return true;
  }
  if (name == "api_has_shape_wrong_type") {
    Json j = Json::object{{"id", "not_a_number"}};
    const bool ok = j.has_shape({{"id", Json::NUMBER}}, r.err);
    r.desc = "has_shape_wrong_type";
    gdb_probe("shape_err", r.err);
    r.ok = ok;
    r.value = "err=" + sanitizeForLine(r.err);
    return true;
  }

  // ---------------- edge.tsv: エスケープ・Unicode・数値境界・深さ・コメント異常・cstr ----------------
  if (name == "edge_escapes_roundtrip") {
    const std::string src = "\"\\b\\f\\n\\r\\t\\\"\\\\\\/\"";
    r = runParseCase(src, JsonParse::STANDARD, "all_std_escapes");
    return true;
  }
  if (name == "edge_unicode_bmp") {
    const std::string src = "\"\\u0041\\u00e9\\u3042\\u004A\"";
    r = runParseCase(src, JsonParse::STANDARD, "unicode_1_2_3_byte");
    return true;
  }
  if (name == "edge_surrogate_pair") {
    const std::string src = "\"\\uD83D\\uDE00\"";
    r = runParseCase(src, JsonParse::STANDARD, "surrogate_pair_emoji");
    return true;
  }
  if (name == "edge_lone_high_surrogate") {
    const std::string src = "\"\\uD83D\\n\\uD83Da\\uD83D\\u0041\\uD83D\"";
    r = runParseCase(src, JsonParse::STANDARD, "lone_high_surrogate_flushes");
    return true;
  }
  if (name == "edge_dump_ctrl_and_sep") {
    std::string s;
    s += '\x01';
    s += "\xe2\x80\xa8";
    s += "\xe2\x80\xa9";
    s += "Z";
    Json j(s);
    r.desc = "dump_ctrl_u2028_u2029";
    r.dump = j.dump();
    gdb_probe("ctrl_dump", r.dump);
    r.ok = true;
    r.value = "dump=" + r.dump;
    return true;
  }
  if (name == "edge_str_eof") {
    r = runParseCase("\"unterminated", JsonParse::STANDARD, "unterminated_string");
    return true;
  }
  if (name == "edge_str_eof_after_bs") {
    r = runParseCase("\"abc\\", JsonParse::STANDARD, "eof_after_backslash");
    return true;
  }
  if (name == "edge_str_unescaped_ctrl") {
    std::string src = "\"a";
    src += '\x01';
    src += "b\"";
    r = runParseCase(src, JsonParse::STANDARD, "unescaped_ctrl_0x01");
    return true;
  }
  if (name == "edge_str_bad_escape") {
    r = runParseCase("\"\\x\"", JsonParse::STANDARD, "invalid_escape_x");
    return true;
  }
  if (name == "edge_str_short_u") {
    r = runParseCase("\"\\u12\"", JsonParse::STANDARD, "short_u_escape");
    return true;
  }
  if (name == "edge_str_bad_u_hex") {
    r = runParseCase("\"\\u12g4\"", JsonParse::STANDARD, "bad_u_hex");
    return true;
  }
  if (name == "edge_num_zero_neg") {
    Json arr = Json::array{
      Json::parse("0", r.err),
      Json::parse("-0", r.err),
      Json::parse("-42", r.err),
      Json::parse("-0.5", r.err)
    };
    r.desc = "zero_neg_numbers";
    r.dump = arr.dump();
    gdb_probe("num_dump", r.dump);
    r.ok = r.err.empty();
    r.value = "dump=" + r.dump;
    return true;
  }
  if (name == "edge_num_large_int") {
    r = runParseCase("1234567890123456");
    return true;
  }
  if (name == "edge_num_exp") {
    std::string e1, e2, e3, e4;
    Json arr = Json::array{
      Json::parse("1e5", e1),
      Json::parse("1E2", e2),
      Json::parse("2.5e+3", e3),
      Json::parse("5e-2", e4)
    };
    r.desc = "exponent_forms";
    r.dump = arr.dump();
    gdb_probe("exp_dump", r.dump);
    r.ok = e1.empty() && e2.empty() && e3.empty() && e4.empty();
    r.value = "dump=" + r.dump;
    return true;
  }
  if (name == "edge_num_leading_zero") {
    r = runParseCase("01");
    return true;
  }
  if (name == "edge_num_invalid_minus") {
    r = runParseCase("-a");
    return true;
  }
  if (name == "edge_num_bad_fraction") {
    r = runParseCase("1.");
    return true;
  }
  if (name == "edge_num_bad_exponent") {
    r = runParseCase("1e+");
    return true;
  }
  if (name == "edge_depth_ok") {
    const std::string src = std::string(200, '[') + "0" + std::string(200, ']');
    r = runParseCase(src, JsonParse::STANDARD, "depth_200_ok");
    if (r.ok) {
      r.value = "ok=true,len=" + std::to_string(r.dump.size());
    }
    return true;
  }
  if (name == "edge_depth_exceed") {
    const std::string src = std::string(202, '[') + std::string(202, ']');
    r = runParseCase(src, JsonParse::STANDARD, "depth_202_exceed");
    return true;
  }
  if (name == "edge_parse_cstr_null") {
    r = runParseCStrCase(nullptr, "nullptr_cstr");
    return true;
  }
  if (name == "edge_parse_cstr_valid") {
    r = runParseCStrCase("{\"c\":1}", "valid_cstr");
    return true;
  }
  if (name == "edge_comment_eof_slash") {
    r = runParseCase("/", JsonParse::COMMENTS, "single_slash_eof");
    return true;
  }
  if (name == "edge_comment_block_short") {
    r = runParseCase("/*", JsonParse::COMMENTS, "block_comment_eof_at_start");
    return true;
  }
  if (name == "edge_comment_block_unterm") {
    r = runParseCase("/*abc", JsonParse::COMMENTS, "block_comment_unterminated");
    return true;
  }
  if (name == "edge_comment_malformed") {
    r = runParseCase("/a", JsonParse::COMMENTS, "malformed_comment");
    return true;
  }

  return false;
}

void printUsage(const char *prog) {
  std::cerr << "使い方:\n"
            << "  " << prog << " json11 <case>\n"
            << "出力: IN_CASE= / IN_DESC= / RET=NML|ERR / VALUE=...\n"
            << "終了コード: 0=NML 1=ERR 2=引数不正\n";
}

} // namespace

int main(int argc, char **argv) {
  if (argc == 2 && std::strcmp(argv[1], "-h") == 0) {
    printUsage(argv[0]);
    return 0;
  }
  if (argc != 3 || std::strcmp(argv[1], "json11") != 0) {
    printUsage(argv[0]);
    return 2;
  }

  const std::string caseName = argv[2];
  CaseResult result;
  result.ok = false;
  if (!dispatchCase(caseName, result)) {
    printUsage(argv[0]);
    return 2;
  }

  std::cout << "IN_CASE=" << caseName << std::endl;
  std::cout << "IN_DESC=" << result.desc << std::endl;
  std::cout << "RET=" << (result.ok ? "NML" : "ERR") << std::endl;
  std::cout << "VALUE=" << result.value << std::endl;
  return result.ok ? 0 : 1;
}
