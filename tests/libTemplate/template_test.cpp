// libTemplate の公開 API テスト（新規 libXxx 作成時の doctest 雛形）
#include "doctest/doctest.h"
#include "libTemplate/template.hpp"

TEST_CASE("formatGreeting: 名前を指定すると挨拶文字列を返す") {
    CHECK(tmpl::formatGreeting("Alice") == "Hello, Alice!");
}

TEST_CASE("formatGreeting: 空文字なら既定の対象名 world を使う") {
    CHECK(tmpl::formatGreeting("") == "Hello, world!");
}
