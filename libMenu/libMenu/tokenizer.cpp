#include "tokenizer.hpp"

#include <sstream>
#include <regex>
#include <charconv>
#include <iostream>
#include <cctype>
#include <system_error>

namespace util {

// 文字列分割
std::vector<std::string> Tokenizer::splitWords(const std::string& s) {
    std::istringstream iss(s);
    std::vector<std::string> tokens;
    if (!s.empty()) {
        tokens.reserve(s.length() / 2);
    }
    for (std::string t; iss >> t; ) {
        tokens.push_back(t);
    }
    return tokens;
}

// 整数判定
// NOTE: static regex の利用に関するスレッドセーフの注意はヘッダを参照
bool Tokenizer::isIntegerToken(const std::string& s) {
    if (s.empty()) return false;
    static const std::regex re(R"(^[+-]?\d+$)");
    return std::regex_match(s, re);
}

// 浮動小数点判定
// NOTE: static regex の利用に関するスレッドセーフの注意はヘッダを参照
bool Tokenizer::isFloatingToken(const std::string& s) {
    if (s.empty()) return false;
    static const std::regex re(
        R"(^[+-]?(?:\d+\.\d*|\.\d+|\d+(?:\.\d*)?)(?:[eE][+-]?\d+)?$)"
    );
    return std::regex_match(s, re);
}

// UTF-8 バリデーション（RFC 3629 の表に従う）
// 冗長な表現（C0 80 など）、サロゲート（U+D800〜U+DFFF）、U+10FFFF を超える値は不正とする。
bool Tokenizer::isValidString(const std::string& s) {
    const size_t len = s.length();
    size_t i = 0;

    while (i < len) {
        const unsigned char c = static_cast<unsigned char>(s[i]);

        // ASCII (1バイト文字)。制御文字 (0x00-0x1F, 0x7F) はタブ・改行・復帰だけを許す
        if (c < 0x80) {
            if (std::iscntrl(static_cast<int>(c)) && c != '\t' && c != '\n' && c != '\r') {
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
            low = 0xA0;  // 冗長な表現を除く
        } else if ((c >= 0xE1 && c <= 0xEC) || c == 0xEE || c == 0xEF) {
            length = 3;
        } else if (c == 0xED) {
            length = 3;
            high = 0x9F; // サロゲートを除く
        } else if (c == 0xF0) {
            length = 4;
            low = 0x90;  // 冗長な表現を除く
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
std::vector<std::string> Tokenizer::filterValidTokens(const std::vector<std::string>& tokens) {
    std::vector<std::string> cleanTokens;
    cleanTokens.reserve(tokens.size());

    for (const auto& tk : tokens) {
        if (isValidString(tk)) {
            cleanTokens.push_back(tk);
        }
    }
    return cleanTokens;
}

// 解析処理
Tokenizer::ParsedVectors Tokenizer::parseTokens(const std::vector<std::string>& tokens) {
    ParsedVectors out;

    for (const auto& tk : tokens) {
        if (isIntegerToken(tk)) {
            try {
                long long v = std::stoll(tk);
                out.ints.push_back(v);
                continue;
            } catch (...) {
                try {
                    double d = std::stod(tk);
                    out.doubles.push_back(d);
                    continue;
                } catch (...) {}
            }
        }

        if (isFloatingToken(tk)) {
            try {
                double d = std::stod(tk);
                out.doubles.push_back(d);
                continue;
            } catch (...) {}
        }

        out.strings.push_back(tk);
    }
    return out;
}

// doubleの正規化
// 元の値に戻せる最短の文字列にする（std::to_chars。例: 0.1 → "0.1"、1e-20 → "1e-20"、
// 3.0 → "3"）。固定小数点と指数表記のうち短い方になる。-0 は "0" にする。
std::string Tokenizer::normalizeDoubleToString(double value) {
    char buf[64];
    const std::to_chars_result res = std::to_chars(buf, buf + sizeof(buf), value);
    if (res.ec != std::errc()) {
        return std::string(); // double の最短表現は 64 バイトに必ず収まる
    }
    std::string s(buf, res.ptr);
    if (s == "-0") s = "0";
    return s;
}

// 文字列ベクタへの変換
std::vector<std::string> Tokenizer::parseToStrVector(
    const std::vector<std::string>& tokens,
    TagStyle tagStyle
) {
    std::vector<std::string> out;
    out.reserve(tokens.size());

    for (const auto& tk : tokens) {
        if (isIntegerToken(tk)) {
            try {
                long long v = std::stoll(tk);
                std::string val = std::to_string(v);
                out.push_back(tagStyle == TagStyle::Prefix ? "INT:" + val : val);
                continue;
            } catch (...) {
                try {
                    double d = std::stod(tk);
                    std::string val = normalizeDoubleToString(d);
                    out.push_back(tagStyle == TagStyle::Prefix ? "FLOAT:" + val : val);
                    continue;
                } catch (...) {}
            }
        }

        if (isFloatingToken(tk)) {
            try {
                double d = std::stod(tk);
                std::string val = normalizeDoubleToString(d);
                out.push_back(tagStyle == TagStyle::Prefix ? "FLOAT:" + val : val);
                continue;
            } catch (...) {}
        }

        out.push_back(tagStyle == TagStyle::Prefix ? "STR:" + tk : tk);
    }
    return out;
}

// 結果表示（iostream に統一）
void Tokenizer::printParsed(const ParsedVectors& pv) {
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
    for (const auto& v : pv.strings) {
        std::cout << v << " ";
    }
    std::cout << "\n";
}

} // namespace util
