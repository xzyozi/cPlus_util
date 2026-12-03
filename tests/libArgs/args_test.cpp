// libArgs のモジュールテスト
//
// 公開 API（toInt / toDouble / toBool / errorName / Command / Parser /
// Result）の
// 現状の動作を固定する。サンプル（libArgs/main.cpp）のケース表テストとは別物。
// 定義の誤り（予約名・重複）は assert
// で停止する仕様のため、ここでは検査しない。
#include <string>
#include <vector>

#include "doctest/doctest.h"
#include "libArgs/args.hpp"

using args::ErrorKind;
using args::Parser;
using args::Result;
using Tokens = std::vector<std::string>;

namespace {

// サブコマンド run / list を持つ解析器（README の使用例と同じ定義）
void defineJobCommands(Parser &parser) {
  parser.addCommand("run", "ジョブを実行する")
      .required("id", 'i', "ジョブID")
      .withDefault("count", 'c', "1", "実行回数")
      .value("ratio", 'r', "比率")
      .flag("verbose", 'v', "詳細を表示する");
  parser.addCommand("list", "ジョブ一覧を表示する")
      .flag("all", 'a', "すべて表示する");
}

} // namespace

// ------------------------------------------------------------ 型変換関数

TEST_CASE("toInt: 末尾まで10進整数として読め、int の範囲内なら成功する") {
  int out = 0;
  CHECK(args::toInt("42", out));
  CHECK(out == 42);
  CHECK(args::toInt("-7", out));
  CHECK(out == -7);
  CHECK(args::toInt("+3", out));
  CHECK(out == 3);
  CHECK(args::toInt("2147483647", out));
  CHECK(out == 2147483647);
}

TEST_CASE("toInt: 失敗したときは out を変更しない") {
  const char *const inputs[] = {"",    " 1",   "1 ",         "abc",        "3x",
                                "1.5", "0x10", "2147483648", "-2147483649"};
  for (const char *input : inputs) {
    CAPTURE(input);
    int out = 99;
    CHECK_FALSE(args::toInt(input, out));
    CHECK(out == 99);
  }
}

TEST_CASE("toDouble: 末尾まで読めて有限の値なら成功する") {
  double out = 0.0;
  CHECK(args::toDouble("1.5", out));
  CHECK(out == doctest::Approx(1.5));
  CHECK(args::toDouble("-2e3", out));
  CHECK(out == doctest::Approx(-2000.0));
  CHECK(args::toDouble(".25", out));
  CHECK(out == doctest::Approx(0.25));
}

TEST_CASE("toDouble: 失敗したときは out を変更しない") {
  const char *const inputs[] = {"",    " 1",  "1.2.3", "abc",
                                "inf", "nan", "1e999"};
  for (const char *input : inputs) {
    CAPTURE(input);
    double out = 9.5;
    CHECK_FALSE(args::toDouble(input, out));
    CHECK(out == doctest::Approx(9.5));
  }
}

TEST_CASE("toBool: 決められた語だけを受け付け、大文字小文字を区別する") {
  const char *const trues[] = {"true", "1", "yes", "on"};
  for (const char *input : trues) {
    CAPTURE(input);
    bool out = false;
    CHECK(args::toBool(input, out));
    CHECK(out);
  }
  const char *const falses[] = {"false", "0", "no", "off"};
  for (const char *input : falses) {
    CAPTURE(input);
    bool out = true;
    CHECK(args::toBool(input, out));
    CHECK_FALSE(out);
  }
  const char *const invalids[] = {"", "TRUE", "Yes", "2", "y"};
  for (const char *input : invalids) {
    CAPTURE(input);
    bool out = true;
    CHECK_FALSE(args::toBool(input, out));
    CHECK(out);
  }
}

TEST_CASE("errorName: エラー種別ごとの名前を返す") {
  CHECK(std::string(args::errorName(ErrorKind::None)) == "none");
  CHECK(std::string(args::errorName(ErrorKind::UnknownOption)) ==
        "unknown_option");
  CHECK(std::string(args::errorName(ErrorKind::MissingValue)) ==
        "missing_value");
  CHECK(std::string(args::errorName(ErrorKind::UnexpectedValue)) ==
        "unexpected_value");
  CHECK(std::string(args::errorName(ErrorKind::MissingRequired)) ==
        "missing_required");
  CHECK(std::string(args::errorName(ErrorKind::InvalidValue)) ==
        "invalid_value");
  CHECK(std::string(args::errorName(ErrorKind::UnknownCommand)) ==
        "unknown_command");
  CHECK(std::string(args::errorName(ErrorKind::MissingCommand)) ==
        "missing_command");
}

// ------------------------------------------------------------ 正常な解析

TEST_CASE("Parser: サブコマンドと長短オプション、フラグを解析する") {
  Parser parser("prog", "ジョブ管理ツール");
  defineJobCommands(parser);

  const Result r = parser.parse(Tokens{"run", "--id", "C01", "-c", "3", "-v"});

  REQUIRE(r.ok());
  CHECK_FALSE(r.helpRequested());
  CHECK(r.command() == "run");
  std::string id;
  CHECK(r.getString("id", id));
  CHECK(id == "C01");
  int count = 0;
  CHECK(r.getInt("count", count));
  CHECK(count == 3);
  CHECK(r.flag("verbose"));
  CHECK_FALSE(r.has("ratio"));
  CHECK(r.positionals().empty());
}

TEST_CASE(
    "Parser: --name=value の形で値を渡せる。値に = や - 始まりを含めてよい") {
  Parser parser("prog", "");
  defineJobCommands(parser);

  const Result r = parser.parse(Tokens{"run", "--id=a=b", "--ratio=-0.5"});

  REQUIRE(r.ok());
  std::string id;
  CHECK(r.getString("id", id));
  CHECK(id == "a=b");
  double ratio = 0.0;
  CHECK(r.getDouble("ratio", ratio));
  CHECK(ratio == doctest::Approx(-0.5));
}

TEST_CASE(
    "Parser: 既定値を入れ、指定があれば上書きする。同じオプションは後勝ち") {
  Parser parser("prog", "");
  defineJobCommands(parser);

  SUBCASE("指定なし") {
    const Result r = parser.parse(Tokens{"run", "--id", "X"});
    REQUIRE(r.ok());
    CHECK(r.has("count"));
    int count = 0;
    CHECK(r.getInt("count", count));
    CHECK(count == 1);
  }
  SUBCASE("2回指定") {
    const Result r = parser.parse(
        Tokens{"run", "--id", "X", "--count", "2", "--count", "3"});
    REQUIRE(r.ok());
    int count = 0;
    CHECK(r.getInt("count", count));
    CHECK(count == 3);
  }
}

TEST_CASE("Parser: オプションの値として負の数を受け付ける") {
  Parser parser("prog", "");
  defineJobCommands(parser);

  const Result r =
      parser.parse(Tokens{"run", "--id", "X", "--count", "-2", "-r", "-.5"});

  REQUIRE(r.ok());
  int count = 0;
  CHECK(r.getInt("count", count));
  CHECK(count == -2);
  double ratio = 0.0;
  CHECK(r.getDouble("ratio", ratio));
  CHECK(ratio == doctest::Approx(-0.5));
}

TEST_CASE("Parser: -- より後と、- 単独・- で始まらない語は位置引数") {
  Parser parser("prog", "");
  defineJobCommands(parser);

  const Result r = parser.parse(Tokens{"run", "a", "--id", "X", "-", "--",
                                       "--count", "x", "-v", "--help"});

  REQUIRE(r.ok());
  CHECK_FALSE(r.helpRequested());
  const Tokens expected{"a", "-", "--count", "x", "-v", "--help"};
  CHECK(r.positionals() == expected);
  CHECK_FALSE(r.flag("verbose"));
}

TEST_CASE("Parser: サブコマンドがなければ root() の定義で解析する") {
  Parser parser("tool", "ファイルを処理する");
  parser.root()
      .value("output", 'o', "出力先")
      .flag("dry-run", 'n', "書き込まない");

  const Result r =
      parser.parse(Tokens{"-o", "out.txt", "a.txt", "-n", "b.txt"});

  REQUIRE(r.ok());
  CHECK(r.command().empty());
  std::string output;
  CHECK(r.getString("output", output));
  CHECK(output == "out.txt");
  CHECK(r.flag("dry-run"));
  const Tokens expected{"a.txt", "b.txt"};
  CHECK(r.positionals() == expected);
}

TEST_CASE("Parser: parse(argc, argv) は argv[0] を除き、nullptr "
          "の要素は空文字として扱う") {
  Parser parser("tool", "");
  parser.root().flag("verbose", 'v', "");

  SUBCASE("通常") {
    const char *argv[] = {"tool", "-v", "a.txt", nullptr};
    const Result r = parser.parse(3, argv);
    REQUIRE(r.ok());
    CHECK(r.flag("verbose"));
    const Tokens expected{"a.txt"};
    CHECK(r.positionals() == expected);
  }
  SUBCASE("要素が nullptr") {
    const char *argv[] = {"tool", nullptr};
    const Result r = parser.parse(2, argv);
    REQUIRE(r.ok());
    const Tokens expected{""};
    CHECK(r.positionals() == expected);
  }
  SUBCASE("argv が nullptr") {
    const Result r = parser.parse(3, nullptr);
    CHECK(r.ok());
    CHECK(r.positionals().empty());
  }
}

TEST_CASE(
    "Parser: addCommand が返す参照は、後からサブコマンドを追加しても有効") {
  Parser parser("prog", "");
  args::Command &first = parser.addCommand("first", "");
  for (int i = 0; i < 100; ++i) {
    parser.addCommand("cmd" + std::to_string(i), "");
  }
  first.flag("late", 'l', "後から追加したフラグ");

  const Result r = parser.parse(Tokens{"first", "--late"});

  REQUIRE(r.ok());
  CHECK(r.flag("late"));
}

// ------------------------------------------------------------ エラー

TEST_CASE("Parser: 解析エラーの種別とメッセージ") {
  Parser parser("prog", "");
  defineJobCommands(parser);

  struct Case {
    Tokens tokens;
    ErrorKind kind;
  };
  const Case cases[] = {
      {{"run", "--count", "3"}, ErrorKind::MissingRequired},
      {{"run", "--id", "X", "--bogus"}, ErrorKind::UnknownOption},
      {{"run", "--id", "X", "-z"}, ErrorKind::UnknownOption},
      {{"run", "--id", "X", "-vc"},
       ErrorKind::UnknownOption}, // まとめ書きは非対応
      {{"run", "--id", "X", "-c=2"},
       ErrorKind::UnknownOption}, // -n=value は非対応
      {{"run", "--id", "X", "-5"},
       ErrorKind::UnknownOption}, // 位置引数の負の数
      {{"run", "--id"}, ErrorKind::MissingValue},
      {{"run", "--id", "-v"}, ErrorKind::MissingValue},
      {{"run", "--id="}, ErrorKind::MissingValue},
      {{"run", "--id", ""}, ErrorKind::MissingValue},
      {{"run", "-i"}, ErrorKind::MissingValue},
      {{"list", "--all=1"}, ErrorKind::UnexpectedValue},
      {{"stop"}, ErrorKind::UnknownCommand},
      {{}, ErrorKind::MissingCommand},
      {{"-v"}, ErrorKind::MissingCommand},
  };
  for (const Case &c : cases) {
    std::string joined;
    for (const std::string &token : c.tokens) {
      joined += "[" + token + "]";
    }
    CAPTURE(joined);
    const Result r = parser.parse(c.tokens);
    CHECK_FALSE(r.ok());
    CHECK(std::string(args::errorName(r.errorKind())) ==
          args::errorName(c.kind));
  }
}

TEST_CASE("Parser: エラーメッセージにオプション名やサブコマンド名を含める") {
  Parser parser("prog", "");
  defineJobCommands(parser);

  CHECK(parser.parse(Tokens{"run"}).error() ==
        "必須オプションがありません: --id");
  CHECK(parser.parse(Tokens{"run", "--bogus"}).error() ==
        "未定義のオプションです: --bogus");
  CHECK(parser.parse(Tokens{"run", "--id"}).error() ==
        "オプションの値がありません: --id");
  CHECK(parser.parse(Tokens{"list", "--all=1"}).error() ==
        "フラグに値は指定できません: --all");
  CHECK(parser.parse(Tokens{"stop"}).error() == "未知のサブコマンドです: stop");
  CHECK(parser.parse(Tokens{}).error() ==
        "サブコマンドを指定してください（prog --help で一覧を表示）");
}

TEST_CASE("Parser: 最初のエラーで解析を止め、最初の1件だけを持つ") {
  Parser parser("prog", "");
  defineJobCommands(parser);

  const Result r = parser.parse(Tokens{"run", "--bogus", "--id"});

  CHECK(r.errorKind() == ErrorKind::UnknownOption);
  CHECK(r.error() == "未定義のオプションです: --bogus");
}

TEST_CASE("Result: failInvalidValue は InvalidValue "
          "を記録し、既存のエラーを上書きしない") {
  Parser parser("prog", "");
  defineJobCommands(parser);

  SUBCASE("エラーなしの結果に記録する") {
    Result r = parser.parse(Tokens{"run", "--id", "X", "--count", "abc"});
    REQUIRE(r.ok());
    int count = 0;
    CHECK_FALSE(r.getInt("count", count));
    r.failInvalidValue("count", "abc");
    CHECK(r.errorKind() == ErrorKind::InvalidValue);
    CHECK(r.error() == "オプションの値を変換できません: --count=abc");

    r.failInvalidValue("ratio", "x");
    CHECK(r.error() == "オプションの値を変換できません: --count=abc");
  }
  SUBCASE("解析エラーがある結果には記録しない") {
    Result r = parser.parse(Tokens{"run"});
    r.failInvalidValue("count", "abc");
    CHECK(r.errorKind() == ErrorKind::MissingRequired);
  }
}

TEST_CASE("Result: 未定義・未指定のオプションの取得は false を返し、out "
          "を変更しない") {
  Parser parser("prog", "");
  defineJobCommands(parser);
  const Result r = parser.parse(Tokens{"run", "--id", "X"});
  REQUIRE(r.ok());

  CHECK_FALSE(r.has("nothing"));
  CHECK_FALSE(r.flag("nothing"));
  CHECK_FALSE(r.flag("verbose"));
  std::string text = "keep";
  CHECK_FALSE(r.getString("ratio", text));
  CHECK(text == "keep");
}

// ------------------------------------------------------------ help

TEST_CASE("Parser: --help / -h は他のエラーより優先する") {
  Parser parser("prog", "");
  defineJobCommands(parser);

  SUBCASE("登録済みサブコマンドの後ならそのサブコマンドの使い方") {
    const Result r = parser.parse(Tokens{"run", "--bogus", "--help"});
    CHECK(r.ok());
    CHECK(r.helpRequested());
    CHECK(r.command() == "run");
    CHECK(r.helpText().rfind("使い方: prog run [オプション]", 0) == 0);
  }
  SUBCASE("値の位置にあっても値にならない") {
    const Result r = parser.parse(Tokens{"run", "--id", "-h"});
    CHECK(r.ok());
    CHECK(r.helpRequested());
    CHECK(r.command() == "run");
  }
  SUBCASE("未登録の名前の後なら全体の使い方") {
    const Result r = parser.parse(Tokens{"stop", "--help"});
    CHECK(r.ok());
    CHECK(r.helpRequested());
    CHECK(r.command().empty());
    CHECK(r.helpText() == parser.help());
  }
  SUBCASE("サブコマンドなしで --help だけなら全体の使い方") {
    const Result r = parser.parse(Tokens{"--help"});
    CHECK(r.helpRequested());
    CHECK(r.command().empty());
    CHECK(r.helpText() == parser.help());
  }
}

TEST_CASE("Parser: 全体の使い方の形式") {
  Parser parser("prog", "ジョブ管理ツール");
  defineJobCommands(parser);

  const std::string expected =
      "使い方: prog <サブコマンド> [オプション]\n"
      "ジョブ管理ツール\n"
      "\n"
      "サブコマンド:\n"
      "  run   ジョブを実行する\n"
      "  list  ジョブ一覧を表示する\n"
      "\n"
      "各サブコマンドの詳細: prog <サブコマンド> --help\n";
  CHECK(parser.help() == expected);
}

TEST_CASE("Parser: "
          "コマンドの使い方の形式（左列を最長に揃え、必須・既定値を付ける）") {
  Parser parser("tool", "ファイルを処理する");
  parser.root()
      .value("output", 'o', "出力先")
      .withDefault("count", 'c', "1", "回数")
      .required("id", '\0', "ID")
      .flag("dry-run", 'n', "書き込まない");

  const std::string expected = "使い方: tool [オプション] [--] [位置引数...]\n"
                               "ファイルを処理する\n"
                               "\n"
                               "オプション:\n"
                               "  -o, --output <VALUE>  出力先\n"
                               "  -c, --count <VALUE>   回数（既定: 1）\n"
                               "      --id <VALUE>      ID（必須）\n"
                               "  -n, --dry-run         書き込まない\n"
                               "  -h, --help            この使い方を表示する\n";
  CHECK(parser.help() == expected);
  CHECK(parser.help(parser.root()) == expected);

  const Result r = parser.parse(Tokens{"--help"});
  CHECK(r.helpRequested());
  CHECK(r.helpText() == expected);
}
