#include "menu.hpp"

#include <cstddef>
#include <ctime>
#include <exception>
#include <iomanip>
#include <sstream>
#include <utility>

namespace cui {

namespace {

// UTF-8 の1文字のバイト数を返す（RFC 3629 に照らして不正なバイト列は1バイト扱い）
std::size_t utf8CharBytes(const std::string& text, std::size_t pos) {
    const std::size_t remaining = text.size() - pos;
    const unsigned char c = static_cast<unsigned char>(text[pos]);
    if (c < 0x80) return 1;

    std::size_t length = 0;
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
        return 1; // 0x80-0xC1（後続バイト・冗長な表現）、0xF5 以上
    }

    if (length > remaining) return 1;

    const unsigned char second = static_cast<unsigned char>(text[pos + 1]);
    if (second < low || second > high) return 1;
    for (std::size_t j = 2; j < length; ++j) {
        const unsigned char next = static_cast<unsigned char>(text[pos + j]);
        if ((next & 0xC0) != 0x80) return 1;
    }
    return length;
}

// 表示幅 width 桁に合わせる。文字の途中では切らない。
// 表示幅は近似で、1バイト文字を1桁、それ以外（日本語など）を2桁として数える。
// truncate が true なら width を超える文字を切り捨てる。足りない分は空白で埋める。
std::string fitColumns(const std::string& text, std::size_t width, bool truncate) {
    std::string out;
    std::size_t columns = 0;
    std::size_t i = 0;
    while (i < text.size()) {
        const std::size_t bytes = utf8CharBytes(text, i);
        const std::size_t charWidth = (1 == bytes) ? 1 : 2;
        if (truncate && columns + charWidth > width) break;
        out.append(text, i, bytes);
        columns += charWidth;
        i += bytes;
    }
    if (columns < width) out.append(width - columns, ' ');
    return out;
}

// Back / Exit を除いた表示対象の項目一覧を返す
std::vector<const MenuItem*> collectVisibleItems(const Menu& menu) {
    std::vector<const MenuItem*> visible;
    visible.reserve(menu.items().size());
    for (const auto& it : menu.items()) {
        if (it.kind != MenuItemKind::Back && it.kind != MenuItemKind::Exit) {
            visible.push_back(&it);
        }
    }
    return visible;
}

} // namespace

// ===== InputLog =====
std::string InputLog::fmt_time(std::chrono::system_clock::time_point tp) {
    std::time_t tt = std::chrono::system_clock::to_time_t(tp);
    std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm, &tt);
#else
    localtime_r(&tt, &tm);
#endif
    std::ostringstream oss;
    oss << std::put_time(&tm, "%Y-%m-%d %H:%M:%S");
    return oss.str();
}

void InputLog::display(std::ostream& out) const {
    out << "\n[History] Records: " << entries_.size() << "\n";
    out << "-------------------------------------------------------------\n";
    for (const auto& entry : entries_) {
        out << fmt_time(entry.timestamp) << " | "
            << "menu_path: " << fitColumns(entry.menu_path, 15, true) << " | "
            << "In: " << fitColumns(entry.raw_input, 4, false) << " | "
            << "St: " << entry.status << "\n";
    }
    out << "-------------------------------------------------------------\n";
}

// ===== Menu =====
Menu::Menu(std::string title) : title_(std::move(title)) {}
void Menu::add(const MenuItem& item) { items_.push_back(item); }

// ===== Navigator =====
Navigator::Navigator(std::ostream& out, std::istream& in) : out_(out), in_(in) {}

void Navigator::run(const Menu& root) {
    stack_.clear();
    stack_.push_back(&root);
    bool running = true;

    while (running && !stack_.empty()) {
        render();
        int choice = kInvalidInput;
        if (!read_choice(choice)) {
            out_ << "\n[!] 入力が得られませんでした（EOF）。終了します。\n";
            break;
        }
        int n = choice;
        const Menu& cur = *stack_.back();

        // 0: Back/Exit。入力を受けたメニューのパンくずで記録してから戻る
        if (n == 0) {
            log_.record(make_log(last_raw_input_, 0, "ok"));
            if (stack_.size() == 1) { running = false; out_ << "Bye.\n"; }
            else { stack_.pop_back(); }
            continue;
        }

        const std::vector<const MenuItem*> visible = collectVisibleItems(cur);
        const int visibleCount = static_cast<int>(visible.size());
        if (n < 0 || n > visibleCount) {
            log_.record(make_log(last_raw_input_, kInvalidInput, "invalid"));
            out_ << "[!] 番号が不正です。0〜" << visibleCount << " で選択してください。\n\n";
            continue;
        }

        const MenuItem& item = *visible[static_cast<std::size_t>(n - 1)];
        log_.record(make_log(last_raw_input_, n, "ok"));

        switch (item.kind) {
            case MenuItemKind::Action:
                try { if (item.action) (void)item.action(); }
                catch (const std::exception& e) {
                    out_ << "[!] 例外: " << e.what() << "\n";
                    log_.record(make_log("action-exception", n, "error"));
                }
                break;
            case MenuItemKind::Submenu:
                if (item.child) stack_.push_back(item.child);
                else out_ << "[!] 子メニューが設定されていません。\n";
                break;
            case MenuItemKind::Back:
            case MenuItemKind::Exit:
                break;
        }
    }
}

void Navigator::render() const {
    const Menu& m = *stack_.back();
    out_ << "\n    === " << breadcrumb() << " ===\n";
    const std::vector<const MenuItem*> visible = collectVisibleItems(m);
    for (std::size_t i = 0; i < visible.size(); ++i) {
        out_ << "    " << (i + 1) << ") " << visible[i]->label << "\n";
    }
    out_ << "    " << "0) " << (stack_.size() == 1 ? "Exit" : "Back") << "\n";
    out_ << "  番号を入力してください: ";
}

std::string Navigator::breadcrumb() const {
    std::ostringstream oss;
    for (size_t i = 0; i < stack_.size(); ++i) {
        if (i) oss << " > ";
        oss << stack_[i]->title();
    }
    return oss.str();
}

bool Navigator::read_choice(int& out) {
    std::string line;
    if (!std::getline(in_, line)) return false; // EOF
    last_raw_input_ = line;
    std::istringstream iss(line);
    int n;
    if (iss >> n) { out = n; return true; }
    out = kInvalidInput;
    return true;
}

InputLogEntry Navigator::make_log(const std::string& raw, int choice, const std::string& status) const {
    return InputLogEntry{std::chrono::system_clock::now(), breadcrumb(), raw, choice, status};
}

void Navigator::show_history() const {
    log_.display(out_);
}

} // namespace cui
