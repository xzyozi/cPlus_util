#ifndef CUI_MENU_HPP
#define CUI_MENU_HPP

#include <chrono>
#include <functional>
#include <iostream>
#include <string>
#include <vector>

#include "menuItem.hpp"

namespace cui {

// ====== Action 実行コンテキスト ======
struct ActionContext {
    std::ostream& out;
    std::istream& in;
    std::string menuPath;
    int choiceIndex;
    std::string label;
    /// Action 内の詳細操作や外部処理の結果を Navigator の履歴へ記録するフック。
    /// Action の実行中に呼ばれた順に記録されるため、Action 自身の ok/error ログより先に並ぶ。
    /// 内部で Navigator の this を参照するため、Action の実行中のみ有効（保持して後から呼ばないこと）。
    std::function<void(const std::string& raw, const std::string& status)> recordLog;
};

// ====== ログ定義 ======
struct InputLogEntry {
    std::chrono::system_clock::time_point timestamp;
    std::string menuPath;    // "Main > Search" など
    std::string rawInput;    // ユーザ生入力
    int choiceIndex;         // 選択番号（kInvalidInput: 無効）
    std::string status;      // "ok", "invalid", "error" など
    std::string label = "";  // 選択した項目の表示名（"戻る" / "終了" / "" など）
};

class InputLog {
public:
    void record(const InputLogEntry& e) { entries_.push_back(e); }
    const std::vector<InputLogEntry>& entries() const { return entries_; }
    static std::string formatTime(std::chrono::system_clock::time_point tp);
    void display(std::ostream& out) const;
private:
    std::vector<InputLogEntry> entries_;
};

// ====== メニュー ======
class Menu {
public:
    explicit Menu(std::string title);
    void add(const MenuItem& item);
    const std::string& title() const { return title_; }
    const std::vector<MenuItem>& items() const { return items_; }
    std::vector<MenuItem>& items() { return items_; }
private:
    std::string title_;
    std::vector<MenuItem> items_;
};

// ====== ナビゲータ（遷移・表示・入力） ======
class Navigator {
public:
    /// 入力が数値として解釈できなかった場合に返される値
    static constexpr int kInvalidInput = -999;

    explicit Navigator(std::ostream& out = std::cout, std::istream& in = std::cin);
    void run(const Menu& root);
    const std::vector<InputLogEntry>& logs() const { return log_.entries(); }
    void showHistory() const;
private:
    std::ostream& out_;
    std::istream& in_;
    std::vector<const Menu*> stack_;
    InputLog log_;
    std::string lastRawInput_;

    void render() const;
    std::string breadcrumb() const;
    bool readChoice(int& out);
    InputLogEntry makeLog(const std::string& raw, int choice, const std::string& status, const std::string& label = "") const;
};

} // namespace cui

#endif // CUI_MENU_HPP
