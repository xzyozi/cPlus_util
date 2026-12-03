// libMenu の Tokenizer のテスト
//
// 現状の動作を固定するテスト（characterization test）。
// doctest::should_fail() を付けたテストは、Issue #33
// の既知の不具合を「期待する動作」で
// 書いたもの。不具合を直すと「成功したので失敗」と報告されるため、そのときに
// should_fail() を外す。
#include <string>
#include <vector>

#include "doctest/doctest.h"
#include "libMenu/tokenizer.hpp"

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

TEST_CASE("Tokenizer: isValidString は冗長な表現を不正とする" *
          doctest::should_fail()) {
  // Issue #33 の 2。直したら should_fail() を外す
  CHECK_FALSE(Tokenizer::isValidString("\xc0\x80"));
}

TEST_CASE("Tokenizer: isValidString はサロゲートの範囲を不正とする" *
          doctest::should_fail()) {
  // Issue #33 の 2。直したら should_fail() を外す
  CHECK_FALSE(Tokenizer::isValidString("\xed\xa0\x80"));
}

TEST_CASE("Tokenizer: isValidString は U+10FFFF を超える値を不正とする" *
          doctest::should_fail()) {
  // Issue #33 の 2。直したら should_fail() を外す
  CHECK_FALSE(Tokenizer::isValidString("\xf5\x80\x80\x80"));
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

TEST_CASE("Tokenizer: normalizeDoubleToString は 0.1 を 0.1 と出力する" *
          doctest::should_fail()) {
  // Issue #33 の 1。現状は 0.10000000000000001。直したら should_fail() を外す
  CHECK(Tokenizer::normalizeDoubleToString(0.1) == "0.1");
}

TEST_CASE("Tokenizer: normalizeDoubleToString は小さい値を 0 にしない" *
          doctest::should_fail()) {
  // Issue #33 の 1。現状は 1e-20 が "0" になる。直したら should_fail() を外す
  // Approx は絶対誤差も許すため 0
  // と一致してしまう。元の値に戻るかを厳密に比べる
  CHECK(std::stod(Tokenizer::normalizeDoubleToString(1e-20)) == 1e-20);
}
