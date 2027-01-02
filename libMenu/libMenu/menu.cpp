#include "menu.hpp"

#include <algorithm>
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

std::size_t calcDisplayWidth(const std::string& text) {
    std::size_t width = 0;
    std::size_t i = 0;
    while (i < text.size()) {
        const std::size_t bytes = utf8CharBytes(text, i);
        width += (1 == bytes) ? 1 : 2;
        i += bytes;
    }
    return width;
}

std::string takeHeadColumns(const std::string& text, std::size_t maxWidth) {
    std::string out;
    std::size_t width = 0;
    std::size_t i = 0;
    while (i < text.size()) {
        const std::size_t bytes = utf8CharBytes(text, i);
        const std::size_t charWidth = (1 == bytes) ? 1 : 2;
        if (width + charWidth > maxWidth) break;
        out.append(text, i, bytes);
        width += charWidth;
        i += bytes;
    }
    return out;
}

std::string takeTailColumns(const std::string& text, std::size_t maxWidth) {
    struct CharSpan {
        std::size_t offset;
        std::size_t width;
    };
    std::vector<CharSpan> chars;
    std::size_t i = 0;
    while (i < text.size()) {
        const std::size_t bytes = utf8CharBytes(text, i);
        chars.push_back(CharSpan{i, (1 == bytes) ? 1u : 2u});
        i += bytes;
    }

    std::size_t width = 0;
    std::size_t startIdx = chars.size();
    while (startIdx > 0 && width + chars[startIdx - 1].width <= maxWidth) {
        --startIdx;
        width += chars[startIdx].width;
    }
    if (startIdx >= chars.size()) return "";
    return text.substr(chars[startIdx].offset);
}

std::string padRightColumns(std::string text, std::size_t width) {
    const std::size_t current = calcDisplayWidth(text);
    if (current < width) text.append(width - current, ' ');
    return text;
}

// 表示幅 width 桁に合わせる（先頭と末尾を残す中間省略）。
// " > " 区切りの階層がある場合は、先頭セグメントと末尾側のセグメントを優先して残す。
// 表示幅は近似で、1バイト文字を1桁、それ以外（日本語など）を2桁として数える。
std::string fitColumnsMiddle(const std::string& text, std::size_t width) {
    if (calcDisplayWidth(text) <= width) {
        return padRightColumns(text, width);
    }

    const std::string sep = " > ";
    std::vector<std::string> segments;
    std::size_t pos = 0;
    while (true) {
        const std::size_t found = text.find(sep, pos);
        if (found == std::string::npos) {
            segments.push_back(text.substr(pos));
            break;
        }
        segments.push_back(text.substr(pos, found - pos));
        pos = found + sep.size();
    }

    // 3階層以上なら "先頭 > ... > 末尾側..." の形で収まる範囲を残す
    if (segments.size() >= 3) {
        const std::string head = segments.front() + " > ... > ";
        const std::size_t headWidth = calcDisplayWidth(head);
        std::string tail = segments.back();
        if (headWidth + calcDisplayWidth(tail) <= width) {
            for (std::size_t idx = segments.size() - 1; idx > 1; --idx) {
                const std::string candidate = segments[idx - 1] + sep + tail;
                if (headWidth + calcDisplayWidth(candidate) <= width) {
                    tail = candidate;
                } else {
                    break;
                }
            }
            return padRightColumns(head + tail, width);
        }
    }

    // 2階層以上で先頭セグメントが十分短ければ "先頭 > ...末尾" の形にする
    if (segments.size() >= 2) {
        const std::string prefix = segments.front() + sep + "...";
        const std::size_t prefixWidth = calcDisplayWidth(prefix);
        if (prefixWidth + 4 <= width) {
            const std::string tail = takeTailColumns(segments.back(), width - prefixWidth);
            return padRightColumns(prefix + tail, width);
        }
    }

    // 上記に当てはまらない場合は文字単位で先頭と末尾を残して中央を "..." にする
    if (width <= 3) {
        return padRightColumns(takeTailColumns(text, width), width);
    }
    const std::size_t body = width - 3;
    const std::size_t headBudget = body / 2;
    const std::size_t tailBudget = body - headBudget;
    return padRightColumns(
        takeHeadColumns(text, headBudget) + "..." + takeTailColumns(text, tailBudget),
        width);
}

} // namespace

// ===== InputLog =====
std::string InputLog::formatTime(std::chrono::system_clock::time_point tp) {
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
    out << "\n[履歴] 件数: " << entries_.size() << "\n";
    out << "---------------------------------------------------------------------------------------------\n";
    for (const auto& entry : entries_) {
        out << formatTime(entry.timestamp) << " | "
            << "経路: " << fitColumnsMiddle(entry.menuPath, 24) << " | "
            << "入力: " << fitColumns(entry.rawInput, 4, false) << " | "
            << "状態: " << entry.status << " | "
            << "項目: " << (entry.label.empty() ? "-" : entry.label) << "\n";
    }
    out << "---------------------------------------------------------------------------------------------\n";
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
        if (!readChoice(choice)) {
            out_ << "\n[!] 入力が得られませんでした（EOF）。終了します。\n";
            break;
        }
        const int n = choice;
        const Menu& cur = *stack_.back();

        // 0: 戻る/終了。入力を受けたメニューのパンくずで記録してから戻る
        if (n == 0) {
            const bool isRoot = (stack_.size() == 1);
            log_.record(makeLog(lastRawInput_, 0, "ok", isRoot ? "終了" : "戻る"));
            if (isRoot) {
                running = false;
                out_ << "終了します。\n";
            } else {
                stack_.pop_back();
            }
            continue;
        }

        const std::vector<MenuItem>& items = cur.items();
        const int itemCount = static_cast<int>(items.size());
        if (n < 0 || n > itemCount) {
            log_.record(makeLog(lastRawInput_, kInvalidInput, "invalid", ""));
            out_ << "[!] 番号が不正です。0〜" << itemCount << " で選択してください。\n\n";
            continue;
        }

        const MenuItem& item = items[static_cast<std::size_t>(n - 1)];
        switch (item.kind()) {
            case MenuItemKind::Action: {
                const std::string path = breadcrumb();
                const std::string label = item.label();
                ActionContext ctx{
                    out_,
                    in_,
                    path,
                    n,
                    label,
                    [this, path, n, label](const std::string& raw, const std::string& status) {
                        log_.record(InputLogEntry{
                            std::chrono::system_clock::now(), path, raw, n, status, label});
                    },
                };
                // Action 内で親 Menu へ add() されて vector が再確保されても安全なようコピーして呼ぶ
                const Action action = item.action();
                try {
                    if (action) action(ctx);
                    log_.record(makeLog(lastRawInput_, n, "ok", label));
                } catch (const std::exception& e) {
                    out_ << "[!] 例外: " << e.what() << "\n";
                    log_.record(makeLog(lastRawInput_, n, "error", label));
                }
                break;
            }
            case MenuItemKind::Submenu:
                if (!item.child()) {
                    log_.record(makeLog(lastRawInput_, n, "error", item.label()));
                    out_ << "[!] 子メニューが設定されていません。\n";
                } else if (std::find(stack_.begin(), stack_.end(), item.child()) != stack_.end()) {
                    log_.record(makeLog(lastRawInput_, n, "error", item.label()));
                    out_ << "[!] 循環参照を検出したため、サブメニューへ移動できません。\n";
                } else {
                    log_.record(makeLog(lastRawInput_, n, "ok", item.label()));
                    stack_.push_back(item.child());
                }
                break;
        }
    }
}

void Navigator::render() const {
    const Menu& m = *stack_.back();
    out_ << "\n    === " << breadcrumb() << " ===\n";
    const std::vector<MenuItem>& items = m.items();
    for (std::size_t i = 0; i < items.size(); ++i) {
        out_ << "    " << (i + 1) << ") " << items[i].label() << "\n";
    }
    out_ << "    " << "0) " << (stack_.size() == 1 ? "終了" : "戻る") << "\n";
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

bool Navigator::readChoice(int& out) {
    std::string line;
    if (!std::getline(in_, line)) return false; // EOF
    lastRawInput_ = line;
    std::istringstream iss(line);
    int n;
    if (iss >> n) { out = n; return true; }
    out = kInvalidInput;
    return true;
}

InputLogEntry Navigator::makeLog(const std::string& raw, int choice, const std::string& status, const std::string& label) const {
    return InputLogEntry{std::chrono::system_clock::now(), breadcrumb(), raw, choice, status, label};
}

void Navigator::showHistory() const {
    log_.display(out_);
}

} // namespace cui
