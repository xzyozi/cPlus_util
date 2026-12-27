// libMenu の Navigator / InputLog / MenuItem のテスト
//
// Issue #33 の設計決定を反映した API・仕様テスト。
#include <chrono>
#include <cstddef>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "doctest/doctest.h"
#include "libMenu/menu.hpp"

using cui::ActionContext;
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

void noop(ActionContext&) {}

// RFC 3629 に基づく最小の UTF-8 検査（libMenu 単体でテストするためローカルに保持）
bool isValidUtf8(const std::string& s) {
    std::size_t i = 0;
    while (i < s.size()) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        if (c < 0x80) {
            ++i;
            continue;
        }
        std::size_t len = 0;
        unsigned char low = 0x80;
        unsigned char high = 0xBF;
        if (c >= 0xC2 && c <= 0xDF) {
            len = 2;
        } else if (c == 0xE0) {
            len = 3;
            low = 0xA0;
        } else if ((c >= 0xE1 && c <= 0xEC) || c == 0xEE || c == 0xEF) {
            len = 3;
        } else if (c == 0xED) {
            len = 3;
            high = 0x9F;
        } else if (c == 0xF0) {
            len = 4;
            low = 0x90;
        } else if (c >= 0xF1 && c <= 0xF3) {
            len = 4;
        } else if (c == 0xF4) {
            len = 4;
            high = 0x8F;
        } else {
            return false;
        }
        if (i + len > s.size()) return false;
        const unsigned char second = static_cast<unsigned char>(s[i + 1]);
        if (second < low || second > high) return false;
        for (std::size_t j = 2; j < len; ++j) {
            if ((static_cast<unsigned char>(s[i + j]) & 0xC0) != 0x80) return false;
        }
        i += len;
    }
    return true;
}

} // namespace

TEST_CASE("Navigator: ルートで 0 を入力すると終了し、履歴に1件記録する") {
    Menu root("Main");
    Session s("0\n");
    s.nav.run(root);

    const std::vector<InputLogEntry>& logs = s.nav.logs();
    REQUIRE(logs.size() == 1u);
    CHECK(logs[0].menuPath == "Main");
    CHECK(logs[0].rawInput == "0");
    CHECK(logs[0].choiceIndex == 0);
    CHECK(logs[0].status == "ok");
    CHECK(logs[0].label == "終了");
    CHECK(contains(s.out.str(), "0) 終了"));
    CHECK(contains(s.out.str(), "終了します。"));
}

TEST_CASE("Navigator: Action を選ぶと実行し、同じメニューに戻る") {
    int count = 0;
    Menu root("Main");
    root.add(MenuItem::actionItem("Count", [&count](ActionContext&) { ++count; }));

    Session s("1\n1\n0\n");
    s.nav.run(root);

    CHECK(count == 2);
    const std::vector<InputLogEntry>& logs = s.nav.logs();
    REQUIRE(logs.size() == 3u);
    CHECK(logs[0].menuPath == "Main");
    CHECK(logs[0].rawInput == "1");
    CHECK(logs[0].choiceIndex == 1);
    CHECK(logs[0].status == "ok");
    CHECK(logs[0].label == "Count");
    CHECK(logs[2].choiceIndex == 0);
    CHECK(logs[2].label == "終了");
    CHECK(contains(s.out.str(), "1) Count"));
}

TEST_CASE("Navigator: Action はコンテキスト経由で差し替えた入出力とログフックを使える") {
    std::string captured;
    Menu root("Main");
    root.add(MenuItem::actionItem("Echo", [&captured](ActionContext& ctx) {
        std::getline(ctx.in, captured);
        ctx.out << "echo:" << captured << "\n";
        ctx.recordLog("sub:" + captured, "custom");
        CHECK(ctx.menuPath == "Main");
        CHECK(ctx.choiceIndex == 1);
        CHECK(ctx.label == "Echo");
    }));

    Session s("1\nhello\n0\n");
    s.nav.run(root);

    CHECK(captured == "hello");
    CHECK(contains(s.out.str(), "echo:hello"));
    const std::vector<InputLogEntry>& logs = s.nav.logs();
    REQUIRE(logs.size() == 3u);
    CHECK(logs[0].rawInput == "sub:hello");
    CHECK(logs[0].status == "custom");
    CHECK(logs[0].label == "Echo");
    CHECK(logs[1].rawInput == "1");
    CHECK(logs[1].status == "ok");
    CHECK(logs[1].label == "Echo");
    CHECK(logs[2].choiceIndex == 0);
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
    CHECK(contains(out, "0) 戻る"));

    const std::vector<InputLogEntry>& logs = s.nav.logs();
    REQUIRE(logs.size() == 3u);
    CHECK(logs[0].menuPath == "Main");
    CHECK(logs[0].choiceIndex == 1);
    CHECK(logs[0].label == "Go Sub");
    CHECK(logs[1].choiceIndex == 0);
    // 0 で戻った履歴は、入力を受けたメニューのパンくずで記録する（Issue #33 の 4）
    CHECK(logs[1].menuPath == "Main > Sub");
    CHECK(logs[1].label == "戻る");
    CHECK(logs[2].menuPath == "Main");
    CHECK(logs[2].label == "終了");
}

TEST_CASE("Navigator: 数値として読めない入力は不正として記録し、再表示する") {
    int count = 0;
    Menu root("Main");
    root.add(MenuItem::actionItem("Count", [&count](ActionContext&) { ++count; }));

    Session s("abc\n0\n");
    s.nav.run(root);

    CHECK(count == 0);
    const std::vector<InputLogEntry>& logs = s.nav.logs();
    REQUIRE(logs.size() == 2u);
    CHECK(logs[0].rawInput == "abc");
    CHECK(logs[0].choiceIndex == Navigator::kInvalidInput);
    CHECK(logs[0].status == "invalid");
    CHECK(logs[0].label.empty());
    CHECK(contains(s.out.str(), "0〜1 で選択してください"));
}

TEST_CASE("Navigator: 範囲外の番号と負の番号は不正として記録する") {
    int count = 0;
    Menu root("Main");
    root.add(MenuItem::actionItem("Count", [&count](ActionContext&) { ++count; }));

    Session s("2\n-1\n0\n");
    s.nav.run(root);

    CHECK(count == 0);
    const std::vector<InputLogEntry>& logs = s.nav.logs();
    REQUIRE(logs.size() == 3u);
    CHECK(logs[0].rawInput == "2");
    CHECK(logs[0].choiceIndex == Navigator::kInvalidInput);
    CHECK(logs[0].status == "invalid");
    CHECK(logs[1].rawInput == "-1");
    CHECK(logs[1].status == "invalid");
}

TEST_CASE("Navigator: 行の先頭の整数を選択番号とする") {
    int count = 0;
    Menu root("Main");
    root.add(MenuItem::actionItem("Count", [&count](ActionContext&) { ++count; }));

    Session s("1abc\n  1  \n0\n");
    s.nav.run(root);

    CHECK(count == 2);
    const std::vector<InputLogEntry>& logs = s.nav.logs();
    REQUIRE(logs.size() == 3u);
    CHECK(logs[0].rawInput == "1abc");
    CHECK(logs[0].choiceIndex == 1);
    CHECK(logs[1].rawInput == "  1  ");
    CHECK(logs[1].choiceIndex == 1);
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
        root.add(MenuItem::actionItem("Count", [&count](ActionContext&) { ++count; }));
        Session s("1\n");
        s.nav.run(root);

        CHECK(count == 1);
        CHECK(s.nav.logs().size() == 1u);
        CHECK(contains(s.out.str(), "EOF"));
    }
}

TEST_CASE("Navigator: Action の std::exception は捕捉して error 1件のみ記録する") {
    Menu root("Main");
    root.add(MenuItem::actionItem("Boom", [](ActionContext&) { throw std::runtime_error("boom"); }));

    Session s("1\n0\n");
    s.nav.run(root);

    CHECK(contains(s.out.str(), "[!] 例外: boom"));
    const std::vector<InputLogEntry>& logs = s.nav.logs();
    // 1回の入力につき1件のみ記録（Issue #33 決定）
    REQUIRE(logs.size() == 2u);
    CHECK(logs[0].rawInput == "1");
    CHECK(logs[0].choiceIndex == 1);
    CHECK(logs[0].status == "error");
    CHECK(logs[0].label == "Boom");
    CHECK(logs[1].choiceIndex == 0);
    CHECK(logs[1].status == "ok");
}

TEST_CASE("Navigator: std::exception 以外の例外は捕捉しない") {
    Menu root("Main");
    root.add(MenuItem::actionItem("Throw int", [](ActionContext&) { throw 1; }));

    Session s("1\n");
    CHECK_THROWS_AS(s.nav.run(root), int);
}

TEST_CASE("MenuItem: getter から生成時の情報を参照できる") {
    Menu sub("Sub");
    const MenuItem act = MenuItem::actionItem("Run", &noop);
    CHECK(act.label() == "Run");
    CHECK(act.kind() == cui::MenuItemKind::Action);
    CHECK(static_cast<bool>(act.action()));
    CHECK(act.child() == nullptr);

    const MenuItem sm = MenuItem::submenuItem("Go", sub);
    CHECK(sm.label() == "Go");
    CHECK(sm.kind() == cui::MenuItemKind::Submenu);
    CHECK(sm.child() == &sub);
}

TEST_CASE("Navigator: showHistory は記録件数と各行を日本語で出力する") {
    Menu root("Main");
    Session s("0\n");
    s.nav.run(root);
    s.out.str("");

    s.nav.showHistory();

    const std::string out = s.out.str();
    CHECK(contains(out, "[履歴] 件数: 1"));
    CHECK(contains(out, "経路: Main"));
    CHECK(contains(out, "状態: ok"));
    CHECK(contains(out, "項目: 終了"));
}

TEST_CASE("InputLog: 日本語のパンくずを表示しても不正な UTF-8 を出力しない") {
    // Issue #33 の 3。以前は15バイトで切っていたため「設」の途中で切れた
    cui::InputLog log;
    log.record(InputLogEntry{std::chrono::system_clock::now(), "aメニュー設定", "1", 1, "ok"});

    std::ostringstream out;
    log.display(out);

    CHECK(isValidUtf8(out.str()));
}

TEST_CASE("Navigator: submenuItem の循環参照を検出して遷移を防ぐ") {
    Menu root("Main");
    Menu sub("Sub");
    root.add(MenuItem::submenuItem("Go Sub", sub));
    sub.add(MenuItem::submenuItem("Back To Main", root));

    Session s("1\n1\n0\n0\n");
    s.nav.run(root);

    CHECK(contains(s.out.str(), "循環参照を検出したため"));
    const std::vector<InputLogEntry>& logs = s.nav.logs();
    REQUIRE(logs.size() == 4u);
    CHECK(logs[0].menuPath == "Main");
    CHECK(logs[0].status == "ok");
    CHECK(logs[1].menuPath == "Main > Sub");
    CHECK(logs[1].status == "error");
    CHECK(logs[1].label == "Back To Main");
    CHECK(logs[2].menuPath == "Main > Sub");
    CHECK(logs[2].label == "戻る");
    CHECK(logs[3].menuPath == "Main");
    CHECK(logs[3].label == "終了");
}

TEST_CASE("InputLog: パンくずは表示幅24桁で揃え、超える分は中間省略する") {
    // 表示幅は1バイト文字を1桁、それ以外を2桁として数える
    cui::InputLog log;
    log.record(InputLogEntry{std::chrono::system_clock::now(), "Main", "1", 1, "ok"});
    log.record(InputLogEntry{std::chrono::system_clock::now(), "Main > Search > Branches", "1", 1, "ok"});
    log.record(InputLogEntry{std::chrono::system_clock::now(), "Main > Search > Branches > Tokyo", "0", 0, "ok"});
    log.record(InputLogEntry{std::chrono::system_clock::now(), "Main > A > B > C > D > E > F", "2", 2, "ok"});
    log.record(InputLogEntry{std::chrono::system_clock::now(), "Main > Settings > VeryLongSubMenuName", "1", 1, "ok"});
    log.record(InputLogEntry{std::chrono::system_clock::now(), "Main > 設定メニュー詳細画面", "1", 1, "ok"});
    log.record(InputLogEntry{std::chrono::system_clock::now(), "とても長い単独の日本語メニュータイトル表示テスト", "あ", 1, "ok"});

    std::ostringstream out;
    log.display(out);
    const std::string text = out.str();

    CHECK(isValidUtf8(text));
    CHECK(contains(text, "経路: Main                     | 入力: 1    | 状態: ok"));
    CHECK(contains(text, "経路: Main > Search > Branches | 入力: 1    | 状態: ok"));
    CHECK(contains(text, "経路: Main > ... > Tokyo       | 入力: 0    | 状態: ok"));
    CHECK(contains(text, "経路: Main > ... > D > E > F   | 入力: 2    | 状態: ok"));
    CHECK(contains(text, "経路: Main > ...ongSubMenuName | 入力: 1    | 状態: ok"));
    CHECK(contains(text, "経路: Main > ...ニュー詳細画面 | 入力: 1    | 状態: ok"));
    CHECK(contains(text, "経路: とても長い...表示テスト  | 入力: あ   | 状態: ok"));
}

TEST_CASE("InputLog: 不正な UTF-8 バイトが混入しても後続の ASCII 文字を消費しない") {
    cui::InputLog log;
    log.record(InputLogEntry{std::chrono::system_clock::now(), "\xc0""abcdef", "1", 1, "ok"});

    std::ostringstream out;
    log.display(out);
    const std::string text = out.str();

    // "\xc0" は1バイト・1桁幅扱いとなり、"abcdef" がそのまま残る（計7桁 + 埋め空白17個）
    CHECK(contains(text, "経路: \xc0""abcdef                  | 入力: 1    | 状態: ok | 項目: -"));
}

TEST_CASE("InputLog: display は行末に項目名（空なら -）を出力する") {
    cui::InputLog log;
    log.record(InputLogEntry{std::chrono::system_clock::now(), "Main", "1", 1, "ok", "検索メニュー"});
    log.record(InputLogEntry{std::chrono::system_clock::now(), "Main", "0", 0, "ok", "終了"});
    log.record(InputLogEntry{std::chrono::system_clock::now(), "Main", "x", Navigator::kInvalidInput, "invalid", ""});

    std::ostringstream out;
    log.display(out);
    const std::string text = out.str();

    CHECK(contains(text, "状態: ok | 項目: 検索メニュー\n"));
    CHECK(contains(text, "状態: ok | 項目: 終了\n"));
    CHECK(contains(text, "状態: invalid | 項目: -\n"));
}

TEST_CASE("Navigator: Action 内で親 Menu へ項目追加して vector が再確保されても安全に完了する") {
    Menu root("Main");
    bool ran = false;
    root.add(MenuItem::actionItem("Grow", [&root, &ran](ActionContext& ctx) {
        ran = true;
        // vector<MenuItem> の再確保を確実に起こす
        for (int i = 0; i < 64; ++i) {
            root.add(MenuItem::actionItem("Added", &noop));
        }
        ctx.out << "grew\n";
    }));

    Session s("1\n0\n");
    s.nav.run(root);

    CHECK(ran);
    CHECK(contains(s.out.str(), "grew"));
    CHECK(root.items().size() == 65u);
    REQUIRE(s.nav.logs().size() == 2u);
    CHECK(s.nav.logs()[0].status == "ok");
    CHECK(s.nav.logs()[0].label == "Grow");
}
