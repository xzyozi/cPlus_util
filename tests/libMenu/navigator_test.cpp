// libMenu の Navigator / InputLog のテスト
//
// 現状の動作を固定するテスト（characterization test）。
// 既知の不具合は should_fail() を付けて記録する（構成ルール 5.1）。
// Issue #33 の 3・4 は修正済み。
#include <chrono>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "doctest/doctest.h"
#include "libMenu/menu.hpp"
#include "libMenu/tokenizer.hpp"

using cui::InputLogEntry;
using cui::Menu;
using cui::MenuItem;
using cui::Navigator;

namespace {

// 入力を文字列で与え、出力を文字列で受け取る Navigator
struct Session {
    std::istringstream in;
    std::ostringstream out;
    Navigator nav;

    explicit Session(const std::string& input) : in(input), out(), nav(out, in) {}
};

bool contains(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}

int noop() { return 0; }

} // namespace

TEST_CASE("Navigator: ルートで 0 を入力すると終了し、履歴に1件記録する") {
    Menu root("Main");
    Session s("0\n");
    s.nav.run(root);

    const std::vector<InputLogEntry>& logs = s.nav.logs();
    REQUIRE(logs.size() == 1u);
    CHECK(logs[0].menu_path == "Main");
    CHECK(logs[0].raw_input == "0");
    CHECK(logs[0].choice_index == 0);
    CHECK(logs[0].status == "ok");
    CHECK(contains(s.out.str(), "0) Exit"));
    CHECK(contains(s.out.str(), "Bye."));
}

TEST_CASE("Navigator: Action を選ぶと実行し、同じメニューに戻る") {
    int count = 0;
    Menu root("Main");
    root.add(MenuItem::actionItem("Count", [&count] { ++count; return 0; }));

    Session s("1\n1\n0\n");
    s.nav.run(root);

    CHECK(count == 2);
    const std::vector<InputLogEntry>& logs = s.nav.logs();
    REQUIRE(logs.size() == 3u);
    CHECK(logs[0].menu_path == "Main");
    CHECK(logs[0].raw_input == "1");
    CHECK(logs[0].choice_index == 1);
    CHECK(logs[0].status == "ok");
    CHECK(logs[2].choice_index == 0);
    CHECK(contains(s.out.str(), "1) Count"));
}

TEST_CASE("Navigator: サブメニューへ移り、0 で戻る") {
    Menu root("Main");
    Menu sub("Sub");
    sub.add(MenuItem::actionItem("Noop", &noop));
    root.add(MenuItem::submenuItem("Go Sub", sub));

    Session s("1\n0\n0\n");
    s.nav.run(root);

    const std::string out = s.out.str();
    CHECK(contains(out, "=== Main > Sub ==="));
    CHECK(contains(out, "0) Back"));

    const std::vector<InputLogEntry>& logs = s.nav.logs();
    REQUIRE(logs.size() == 3u);
    CHECK(logs[0].menu_path == "Main");
    CHECK(logs[0].choice_index == 1);
    CHECK(logs[1].choice_index == 0);
    // 0 で戻った履歴は、入力を受けたメニューのパンくずで記録する（Issue #33 の 4）
    CHECK(logs[1].menu_path == "Main > Sub");
    CHECK(logs[2].menu_path == "Main");
}

TEST_CASE("Navigator: 数値として読めない入力は不正として記録し、再表示する") {
    int count = 0;
    Menu root("Main");
    root.add(MenuItem::actionItem("Count", [&count] { ++count; return 0; }));

    Session s("abc\n0\n");
    s.nav.run(root);

    CHECK(count == 0);
    const std::vector<InputLogEntry>& logs = s.nav.logs();
    REQUIRE(logs.size() == 2u);
    CHECK(logs[0].raw_input == "abc");
    CHECK(logs[0].choice_index == Navigator::kInvalidInput);
    CHECK(logs[0].status == "invalid");
    CHECK(contains(s.out.str(), "0〜1 で選択してください"));
}

TEST_CASE("Navigator: 範囲外の番号と負の番号は不正として記録する") {
    int count = 0;
    Menu root("Main");
    root.add(MenuItem::actionItem("Count", [&count] { ++count; return 0; }));

    Session s("2\n-1\n0\n");
    s.nav.run(root);

    CHECK(count == 0);
    const std::vector<InputLogEntry>& logs = s.nav.logs();
    REQUIRE(logs.size() == 3u);
    CHECK(logs[0].raw_input == "2");
    CHECK(logs[0].choice_index == Navigator::kInvalidInput);
    CHECK(logs[0].status == "invalid");
    CHECK(logs[1].raw_input == "-1");
    CHECK(logs[1].status == "invalid");
}

TEST_CASE("Navigator: 行の先頭の整数を選択番号とする") {
    int count = 0;
    Menu root("Main");
    root.add(MenuItem::actionItem("Count", [&count] { ++count; return 0; }));

    Session s("1abc\n  1  \n0\n");
    s.nav.run(root);

    CHECK(count == 2);
    const std::vector<InputLogEntry>& logs = s.nav.logs();
    REQUIRE(logs.size() == 3u);
    CHECK(logs[0].raw_input == "1abc");
    CHECK(logs[0].choice_index == 1);
    CHECK(logs[1].raw_input == "  1  ");
    CHECK(logs[1].choice_index == 1);
}

TEST_CASE("Navigator: 標準入力が EOF になると終了する") {
    SUBCASE("入力なし") {
        Menu root("Main");
        Session s("");
        s.nav.run(root);

        CHECK(s.nav.logs().empty());
        CHECK(contains(s.out.str(), "EOF"));
    }
    SUBCASE("Action の実行後に EOF") {
        int count = 0;
        Menu root("Main");
        root.add(MenuItem::actionItem("Count", [&count] { ++count; return 0; }));
        Session s("1\n");
        s.nav.run(root);

        CHECK(count == 1);
        CHECK(s.nav.logs().size() == 1u);
        CHECK(contains(s.out.str(), "EOF"));
    }
}

TEST_CASE("Navigator: Action の std::exception は捕捉して履歴に error を記録する") {
    Menu root("Main");
    root.add(MenuItem::actionItem("Boom", []() -> int { throw std::runtime_error("boom"); }));

    Session s("1\n0\n");
    s.nav.run(root);

    CHECK(contains(s.out.str(), "[!] 例外: boom"));
    const std::vector<InputLogEntry>& logs = s.nav.logs();
    // 1回の入力で ok と error の2件を記録する（Issue #33 の軽微）
    REQUIRE(logs.size() == 3u);
    CHECK(logs[0].status == "ok");
    CHECK(logs[1].raw_input == "action-exception");
    CHECK(logs[1].choice_index == 1);
    CHECK(logs[1].status == "error");
    CHECK(logs[2].choice_index == 0);
}

TEST_CASE("Navigator: std::exception 以外の例外は捕捉しない") {
    Menu root("Main");
    root.add(MenuItem::actionItem("Throw int", []() -> int { throw 1; }));

    Session s("1\n");
    CHECK_THROWS_AS(s.nav.run(root), int);
}

TEST_CASE("Navigator: backItem と exitItem は表示せず、番号にも数えない") {
    int countA = 0;
    int countB = 0;
    Menu root("Main");
    root.add(MenuItem::backItem());
    root.add(MenuItem::actionItem("A", [&countA] { ++countA; return 0; }));
    root.add(MenuItem::exitItem());
    root.add(MenuItem::actionItem("B", [&countB] { ++countB; return 0; }));

    Session s("2\n3\n0\n");
    s.nav.run(root);

    const std::string out = s.out.str();
    CHECK(contains(out, "1) A"));
    CHECK(contains(out, "2) B"));
    CHECK_FALSE(contains(out, "3)"));
    CHECK_FALSE(contains(out, "Back"));
    CHECK(countA == 0);
    CHECK(countB == 1);

    const std::vector<InputLogEntry>& logs = s.nav.logs();
    REQUIRE(logs.size() == 3u);
    CHECK(logs[1].raw_input == "3");
    CHECK(logs[1].status == "invalid");
}

TEST_CASE("Navigator: show_history は記録件数と各行を出力する") {
    Menu root("Main");
    Session s("0\n");
    s.nav.run(root);
    s.out.str("");

    s.nav.show_history();

    const std::string out = s.out.str();
    CHECK(contains(out, "[History] Records: 1"));
    CHECK(contains(out, "menu_path: Main"));
    CHECK(contains(out, "St: ok"));
}

TEST_CASE("InputLog: 日本語のパンくずを表示しても不正な UTF-8 を出力しない") {
    // Issue #33 の 3。以前は15バイトで切っていたため「設」の途中で切れた
    cui::InputLog log;
    log.record(InputLogEntry{std::chrono::system_clock::now(), "aメニュー設定", "1", 1, "ok"});

    std::ostringstream out;
    log.display(out);

    CHECK(util::Tokenizer::isValidString(out.str()));
}

TEST_CASE("InputLog: パンくずは表示幅15桁で揃え、超える分は文字単位で切る") {
    // 表示幅は1バイト文字を1桁、それ以外を2桁として数える
    cui::InputLog log;
    log.record(InputLogEntry{std::chrono::system_clock::now(), "Main", "1", 1, "ok"});
    log.record(InputLogEntry{std::chrono::system_clock::now(), "設定メニュー詳細画面", "あ", 1, "ok"});

    std::ostringstream out;
    log.display(out);
    const std::string text = out.str();

    CHECK(contains(text, "menu_path: Main            | In: 1    | St: ok"));
    // 7文字で14桁。8文字目で16桁になるので切り、残り1桁を空白で埋める
    CHECK(contains(text, "menu_path: 設定メニュー詳  | In: あ   | St: ok"));
}

TEST_CASE("InputLog: 不正な UTF-8 バイトが混入しても後続の ASCII 文字を消費しない") {
    cui::InputLog log;
    log.record(InputLogEntry{std::chrono::system_clock::now(), "\xc0""abcdef", "1", 1, "ok"});

    std::ostringstream out;
    log.display(out);
    const std::string text = out.str();

    // "\xc0" は1バイト・1桁幅扱いとなり、"abcdef" がそのまま残る（計7桁 + 埋め空白8個）
    CHECK(contains(text, "menu_path: \xc0""abcdef         | In: 1    | St: ok"));
}
