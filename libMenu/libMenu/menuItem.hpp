#ifndef CUI_MENUITEM_HPP
#define CUI_MENUITEM_HPP

#include <functional>
#include <string>

namespace cui {

class Menu; // 前方宣言
struct ActionContext; // 前方宣言

/// Action 項目のコールバック型。Navigator から入出力・ログ連携用コンテキストを受け取る。
using Action = std::function<void(ActionContext&)>;

enum class MenuItemKind { Action, Submenu };

/// メニュー項目。ファクトリメソッド経由でのみ生成できる（生成後の書き換え不可）。
/// child は非所有ポインタ。参照先の Menu は MenuItem より長く生存させる必要がある。
class MenuItem {
public:
    const std::string& label() const { return label_; }
    MenuItemKind kind() const { return kind_; }
    const Action& action() const { return action_; }
    const Menu* child() const { return child_; }

    static MenuItem actionItem(const std::string& label, Action fn);
    static MenuItem submenuItem(const std::string& label, const Menu& child);

private:
    MenuItem() : kind_(MenuItemKind::Action), child_(nullptr) {}

    std::string label_;
    MenuItemKind kind_;
    Action action_;
    const Menu* child_;
};

} // namespace cui
#endif // CUI_MENUITEM_HPP
