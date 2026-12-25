#include <iostream>
#include <string>

#include "libTokenizer/tokenizer.hpp"

int main() {
    using util::Tokenizer;

    const std::string input = "10 2.5 0.1 1e-20 abc 日本語";
    const auto words = Tokenizer::splitWords(input);
    const auto clean = Tokenizer::filterValidTokens(words);
    const auto parsed = Tokenizer::parseTokens(clean);

    std::cout << "入力: " << input << "\n";
    Tokenizer::printParsed(parsed, std::cout);

    std::cout << "[prefix ] ";
    for (const auto& s : Tokenizer::parseToStrVector(clean, Tokenizer::TagStyle::Prefix)) {
        std::cout << s << " ";
    }
    std::cout << "\n";
    return 0;
}
