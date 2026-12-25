#include "tokenizer.hpp"

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <regex>
#include <sstream>

namespace util {

namespace {

enum class TokenKind {
  Int,
  Double,
  String,
};

struct ClassifiedToken {
  TokenKind kind;
  long long intValue = 0;
  double doubleValue = 0.0;
};

ClassifiedToken classifyToken(const std::string &tk) {
  if (Tokenizer::isIntegerToken(tk)) {
    try {
      return ClassifiedToken{TokenKind::Int, std::stoll(tk), 0.0};
    } catch (...) {
      // long long の範囲外は double として扱う。失敗した場合はそのまま文字列にする。
      try {
        return ClassifiedToken{TokenKind::Double, 0, std::stod(tk)};
      } catch (...) {
        return ClassifiedToken{TokenKind::String, 0, 0.0};
      }
    }
  }

  if (Tokenizer::isFloatingToken(tk)) {
    try {
      return ClassifiedToken{TokenKind::Double, 0, std::stod(tk)};
    } catch (...) {
    }
  }

  return ClassifiedToken{TokenKind::String, 0, 0.0};
}

} // namespace

// 文字列分割
std::vector<std::string> Tokenizer::splitWords(const std::string &s) {
  std::istringstream iss(s);
  std::vector<std::string> tokens;
  for (std::string t; iss >> t;) {
    tokens.push_back(t);
  }
  return tokens;
}

// 整数判定
// NOTE: static regex の利用に関するスレッドセーフの注意はヘッダを参照
bool Tokenizer::isIntegerToken(const std::string &s) {
  if (s.empty())
    return false;
  static const std::regex re(R"(^[+-]?\d+$)");
  return std::regex_match(s, re);
}

// 浮動小数点判定
// NOTE: static regex の利用に関するスレッドセーフの注意はヘッダを参照
bool Tokenizer::isFloatingToken(const std::string &s) {
  if (s.empty())
    return false;
  static const std::regex re(
      R"(^[+-]?(?:\d+\.?\d*|\.\d+)(?:[eE][+-]?\d+)?$)");
  return std::regex_match(s, re);
}

// UTF-8 バリデーション（RFC 3629 の表に従う）
// 冗長な表現（C0 80 など）、サロゲート（U+D800〜U+DFFF）、U+10FFFF
// を超える値は不正とする。
bool Tokenizer::isValidString(const std::string &s) {
  const size_t len = s.length();
  size_t i = 0;

  while (i < len) {
    const unsigned char c = static_cast<unsigned char>(s[i]);

    // ASCII (1バイト文字)。制御文字 (0x00-0x1F, 0x7F)
    // はタブ・改行・復帰だけを許す
    if (c < 0x80) {
      if ((c < 0x20 || c == 0x7F) && c != '\t' && c != '\n' && c != '\r') {
        return false;
      }
      ++i;
      continue;
    }

    // 先頭バイトから、バイト数と2バイト目に許す範囲を決める
    size_t length = 0;
    unsigned char low = 0x80;
    unsigned char high = 0xBF;
    if (c >= 0xC2 && c <= 0xDF) {
      length = 2;
    } else if (c == 0xE0) {
      length = 3;
      low = 0xA0; // 冗長な表現を除く
    } else if ((c >= 0xE1 && c <= 0xEC) || c == 0xEE || c == 0xEF) {
      length = 3;
    } else if (c == 0xED) {
      length = 3;
      high = 0x9F; // サロゲートを除く
    } else if (c == 0xF0) {
      length = 4;
      low = 0x90; // 冗長な表現を除く
    } else if (c >= 0xF1 && c <= 0xF3) {
      length = 4;
    } else if (c == 0xF4) {
      length = 4;
      high = 0x8F; // U+10FFFF を超える値を除く
    } else {
      return false; // 0x80-0xC1（後続バイト・冗長な表現）、0xF5 以上
    }

    if (i + length > len) {
      return false;
    }

    const unsigned char second = static_cast<unsigned char>(s[i + 1]);
    if (second < low || second > high) {
      return false;
    }
    for (size_t j = 2; j < length; ++j) {
      const unsigned char next = static_cast<unsigned char>(s[i + j]);
      if ((next & 0xC0) != 0x80) {
        return false;
      }
    }

    i += length;
  }

  return true;
}

// フィルタリング処理
std::vector<std::string>
Tokenizer::filterValidTokens(const std::vector<std::string> &tokens) {
  std::vector<std::string> cleanTokens;
  cleanTokens.reserve(tokens.size());

  for (const auto &tk : tokens) {
    if (isValidString(tk)) {
      cleanTokens.push_back(tk);
    }
  }
  return cleanTokens;
}

// 解析処理
Tokenizer::ParsedVectors
Tokenizer::parseTokens(const std::vector<std::string> &tokens) {
  ParsedVectors out;

  for (const auto &tk : tokens) {
    const ClassifiedToken parsed = classifyToken(tk);
    switch (parsed.kind) {
    case TokenKind::Int:
      out.ints.push_back(parsed.intValue);
      break;
    case TokenKind::Double:
      out.doubles.push_back(parsed.doubleValue);
      break;
    case TokenKind::String:
      out.strings.push_back(tk);
      break;
    }
  }
  return out;
}

// doubleの正規化
// 元の値に戻せる最短の文字列にする（例: 0.1 → "0.1"、1e-20 → "1e-20"、3.0 →
// "3"）。 固定小数点と指数表記のうち短い方になる（同じ長さなら固定小数点）。-0
// は "0" にする。 浮動小数点版の std::to_chars は g++ 11
// 以降でしか使えないため、snprintf と strtod で 有効桁数を 1
// から増やし、元の値に戻る最初の桁数を採用する。
std::string Tokenizer::normalizeDoubleToString(double value) {
  char buf[400]; // 固定小数点表記の double は最大でも約 330 バイト

  if (!std::isfinite(value)) {
    std::snprintf(buf, sizeof(buf), "%g", value);
    return std::string(buf);
  }
  if (value == 0.0)
    return "0"; // -0 もここで "0" になる

  // 元の値に戻る最小の有効桁数を探す（double は 17 桁あれば必ず戻る）
  int digits = 17;
  for (int p = 1; p <= 17; ++p) {
    std::snprintf(buf, sizeof(buf), "%.*e", p - 1, value);
    if (std::strtod(buf, nullptr) == value) {
      digits = p;
      break;
    }
  }

  // 指数表記（例: 1e-20、1.5e+00）
  const int sciLen = std::snprintf(buf, sizeof(buf), "%.*e", digits - 1, value);
  if (sciLen < 0 || static_cast<std::size_t>(sciLen) >= sizeof(buf))
    return "";
  const std::string sci(buf);
  const std::size_t ePos = sci.find('e');
  const long exp10 = (ePos == std::string::npos)
                         ? 0
                         : std::strtol(sci.c_str() + ePos + 1, nullptr, 10);

  // 固定小数点表記（例: 0.1、100）。小数点以下の桁数は有効桁数から求める
  long decimals = static_cast<long>(digits) - 1 - exp10;
  if (decimals < 0)
    decimals = 0;
  const int n = std::snprintf(buf, sizeof(buf), "%.*f",
                              static_cast<int>(decimals), value);
  if (n < 0 || static_cast<std::size_t>(n) >= sizeof(buf))
    return sci;
  const std::string fixed(buf);

  return fixed.size() <= sci.size() ? fixed : sci;
}

// 文字列ベクタへの変換
std::vector<std::string>
Tokenizer::parseToStrVector(const std::vector<std::string> &tokens,
                            TagStyle tagStyle) {
  std::vector<std::string> out;
  out.reserve(tokens.size());

  for (const auto &tk : tokens) {
    const ClassifiedToken parsed = classifyToken(tk);
    switch (parsed.kind) {
    case TokenKind::Int: {
      const std::string val = std::to_string(parsed.intValue);
      out.push_back(tagStyle == TagStyle::Prefix ? "INT:" + val : val);
      break;
    }
    case TokenKind::Double: {
      const std::string val = normalizeDoubleToString(parsed.doubleValue);
      out.push_back(tagStyle == TagStyle::Prefix ? "FLOAT:" + val : val);
      break;
    }
    case TokenKind::String:
      out.push_back(tagStyle == TagStyle::Prefix ? "STR:" + tk : tk);
      break;
    }
  }
  return out;
}

// 結果表示（iostream に統一）
void Tokenizer::printParsed(const ParsedVectors &pv) {
  std::cout << "[ints   ] size=" << pv.ints.size() << " : ";
  for (auto v : pv.ints) {
    std::cout << v << " ";
  }
  std::cout << "\n";

  std::cout << "[doubles] size=" << pv.doubles.size() << " : ";
  for (auto v : pv.doubles) {
    std::cout << v << " ";
  }
  std::cout << "\n";

  std::cout << "[strings] size=" << pv.strings.size() << " : ";
  for (const auto &v : pv.strings) {
    std::cout << v << " ";
  }
  std::cout << "\n";
}

} // namespace util
