// libTokenizer の Tokenizer のテスト
//
// libMenu から分離した Tokenizer の動作テスト（Issue #33 の 5）。
#include <sstream>
#include <string>
#include <vector>

#include "doctest/doctest.h"
#include "libTokenizer/tokenizer.hpp"

using util::Tokenizer;
using Strings = std::vector<std::string>;

TEST_CASE("Tokenizer: splitWords は空白で分割する") {
  const Strings expected{"10", "2.5", "abc"};
  CHECK(Tokenizer::splitWords("  10 2.5\tabc \n") == expected);
  CHECK(Tokenizer::splitWords("").empty());
  CHECK(Tokenizer::splitWords("   ").empty());
}

TEST_CASE("Tokenizer: isIntegerToken は符号付きの10進整数だけを受け付ける") {
  CHECK(Tokenizer::isIntegerToken("10"));
  CHECK(Tokenizer::isIntegerToken("-3"));
  CHECK(Tokenizer::isIntegerToken("+7"));
  CHECK(Tokenizer::isIntegerToken("007"));

  CHECK_FALSE(Tokenizer::isIntegerToken(""));
  CHECK_FALSE(Tokenizer::isIntegerToken("1.5"));
  CHECK_FALSE(Tokenizer::isIntegerToken("1e3"));
  CHECK_FALSE(Tokenizer::isIntegerToken("abc"));
  CHECK_FALSE(Tokenizer::isIntegerToken("-"));
}

TEST_CASE("Tokenizer: isFloatingToken は小数・指数表記・整数を受け付ける") {
  CHECK(Tokenizer::isFloatingToken("2.5"));
  CHECK(Tokenizer::isFloatingToken(".5"));
  CHECK(Tokenizer::isFloatingToken("5."));
  CHECK(Tokenizer::isFloatingToken("1e3"));
  CHECK(Tokenizer::isFloatingToken("-1.5e-3"));
  CHECK(Tokenizer::isFloatingToken("10"));

  CHECK_FALSE(Tokenizer::isFloatingToken(""));
  CHECK_FALSE(Tokenizer::isFloatingToken("."));
  CHECK_FALSE(Tokenizer::isFloatingToken("1e"));
  CHECK_FALSE(Tokenizer::isFloatingToken("e3"));
  CHECK_FALSE(Tokenizer::isFloatingToken("1.2.3"));
  CHECK_FALSE(Tokenizer::isFloatingToken("abc"));
}

TEST_CASE("Tokenizer: isValidString は UTF-8 の形と制御文字を検査する") {
  CHECK(Tokenizer::isValidString(""));
  CHECK(Tokenizer::isValidString("abc"));
  CHECK(Tokenizer::isValidString("日本語"));
  CHECK(Tokenizer::isValidString("a\tb"));
  CHECK(Tokenizer::isValidString("a\nb\r"));

  CHECK_FALSE(Tokenizer::isValidString(std::string("a") + '\x01' + "b"));
  CHECK_FALSE(Tokenizer::isValidString(std::string("a") + '\x7f'));
  CHECK_FALSE(Tokenizer::isValidString("\xff"));
  CHECK_FALSE(
      Tokenizer::isValidString("\xe6\x97")); // 「日」(E6 97 A5) の途中まで
}

TEST_CASE(
    "Tokenizer: isValidString は RFC 3629 の範囲外のバイト列を不正とする") {
  // Issue #33 の 2。以前は冗長な表現・サロゲート・U+10FFFF 超を通していた
  SUBCASE("冗長な表現") {
    CHECK_FALSE(Tokenizer::isValidString("\xc0\x80"));
    CHECK_FALSE(Tokenizer::isValidString("\xc1\xbf"));
    CHECK_FALSE(Tokenizer::isValidString("\xe0\x9f\xbf"));
    CHECK_FALSE(Tokenizer::isValidString("\xf0\x8f\xbf\xbf"));
  }
  SUBCASE("サロゲート（U+D800〜U+DFFF）") {
    CHECK_FALSE(Tokenizer::isValidString("\xed\xa0\x80"));
    CHECK_FALSE(Tokenizer::isValidString("\xed\xbf\xbf"));
  }
  SUBCASE("U+10FFFF を超える値") {
    CHECK_FALSE(Tokenizer::isValidString("\xf4\x90\x80\x80"));
    CHECK_FALSE(Tokenizer::isValidString("\xf5\x80\x80\x80"));
  }
  SUBCASE("後続バイトの不足・不正") {
    CHECK_FALSE(Tokenizer::isValidString("\x80"));
    CHECK_FALSE(Tokenizer::isValidString("\xe6\x97\x41"));
  }
}

TEST_CASE("Tokenizer: isValidString は各範囲の境界の値を正しいとする") {
  CHECK(Tokenizer::isValidString("\xc2\x80"));         // U+0080
  CHECK(Tokenizer::isValidString("\xdf\xbf"));         // U+07FF
  CHECK(Tokenizer::isValidString("\xe0\xa0\x80"));     // U+0800
  CHECK(Tokenizer::isValidString("\xed\x9f\xbf"));     // U+D7FF
  CHECK(Tokenizer::isValidString("\xee\x80\x80"));     // U+E000
  CHECK(Tokenizer::isValidString("\xef\xbf\xbf"));     // U+FFFF
  CHECK(Tokenizer::isValidString("\xf0\x90\x80\x80")); // U+10000
  CHECK(Tokenizer::isValidString("\xf4\x8f\xbf\xbf")); // U+10FFFF
}

TEST_CASE("Tokenizer: filterValidTokens は不正なトークンを除く") {
  const Strings input{"ok", "\xff", "日本"};
  const Strings expected{"ok", "日本"};
  CHECK(Tokenizer::filterValidTokens(input) == expected);
}

TEST_CASE("Tokenizer: parseTokens は整数・小数・文字列に振り分ける") {
  SUBCASE("通常の値") {
    const Tokenizer::ParsedVectors pv =
        Tokenizer::parseTokens({"10", "2.5", "abc", "-3"});
    const std::vector<long long> ints{10, -3};
    const Strings strings{"abc"};
    CHECK(pv.ints == ints);
    REQUIRE(pv.doubles.size() == 1u);
    CHECK(pv.doubles[0] == doctest::Approx(2.5));
    CHECK(pv.strings == strings);
  }
  SUBCASE("long long の範囲を超える整数は double として扱う") {
    const Tokenizer::ParsedVectors pv =
        Tokenizer::parseTokens({"99999999999999999999"});
    CHECK(pv.ints.empty());
    REQUIRE(pv.doubles.size() == 1u);
    CHECK(pv.doubles[0] == doctest::Approx(1e20));
    CHECK(pv.strings.empty());
  }
  SUBCASE("double の範囲を超える値は文字列として扱う") {
    const Tokenizer::ParsedVectors pv = Tokenizer::parseTokens({"1e999"});
    const Strings strings{"1e999"};
    CHECK(pv.ints.empty());
    CHECK(pv.doubles.empty());
    CHECK(pv.strings == strings);
  }
  SUBCASE("long long と double の両方の範囲を超える整数は文字列として扱う") {
    const std::string huge(400, '9');
    const Tokenizer::ParsedVectors pv = Tokenizer::parseTokens({huge});
    CHECK(pv.ints.empty());
    CHECK(pv.doubles.empty());
    CHECK(pv.strings == Strings{huge});
  }
}

TEST_CASE("Tokenizer: parseToStrVector は種類に応じた文字列に変換する") {
  const Strings input{"10", "2.5", "abc", "+7"};

  SUBCASE("TagStyle::Prefix") {
    const Strings expected{"INT:10", "FLOAT:2.5", "STR:abc", "INT:7"};
    CHECK(Tokenizer::parseToStrVector(input, Tokenizer::TagStyle::Prefix) ==
          expected);
  }
  SUBCASE("TagStyle::None（既定）") {
    const Strings expected{"10", "2.5", "abc", "7"};
    CHECK(Tokenizer::parseToStrVector(input) == expected);
  }
}

TEST_CASE("Tokenizer: normalizeDoubleToString は末尾の 0 と小数点を除く") {
  CHECK(Tokenizer::normalizeDoubleToString(2.5) == "2.5");
  CHECK(Tokenizer::normalizeDoubleToString(-1.25) == "-1.25");
  CHECK(Tokenizer::normalizeDoubleToString(3.0) == "3");
  CHECK(Tokenizer::normalizeDoubleToString(100.0) == "100");
  CHECK(Tokenizer::normalizeDoubleToString(-0.0) == "0");
}

TEST_CASE(
    "Tokenizer: normalizeDoubleToString は元の値に戻せる最短の文字列にする") {
  // Issue #33 の 1。以前は 0.1 が 0.10000000000000001、1e-20 が 0 になった
  CHECK(Tokenizer::normalizeDoubleToString(0.1) == "0.1");
  CHECK(Tokenizer::normalizeDoubleToString(1e-20) == "1e-20");
  CHECK(Tokenizer::normalizeDoubleToString(1e300) == "1e+300");
  CHECK(Tokenizer::normalizeDoubleToString(123456.789) == "123456.789");
  CHECK(std::stod(Tokenizer::normalizeDoubleToString(1.0 / 3.0)) == 1.0 / 3.0);
}

TEST_CASE("Tokenizer: parseToStrVector の FLOAT は最短の文字列になる") {
  const Strings input{"0.1", "1e-20"};
  const Strings expected{"FLOAT:0.1", "FLOAT:1e-20"};
  CHECK(Tokenizer::parseToStrVector(input, Tokenizer::TagStyle::Prefix) ==
        expected);
}

TEST_CASE("Tokenizer: printParsed は指定した出力ストリームへ出力する") {
  const Tokenizer::ParsedVectors pv =
      Tokenizer::parseTokens({"10", "2.5", "abc"});
  std::ostringstream out;
  Tokenizer::printParsed(pv, out);
  const std::string text = out.str();
  CHECK(text.find("[ints   ] size=1 : 10 ") != std::string::npos);
  CHECK(text.find("[doubles] size=1 : 2.5 ") != std::string::npos);
  CHECK(text.find("[strings] size=1 : abc ") != std::string::npos);
}
