#include "menuItem.hpp"

#include <utility>

namespace cui {

MenuItem MenuItem::actionItem(const std::string& label, Action fn) {
    MenuItem it;
    it.label_ = label;
    it.kind_ = MenuItemKind::Action;
    it.action_ = std::move(fn);
    it.child_ = nullptr;
    return it;
}

MenuItem MenuItem::submenuItem(const std::string& label, const Menu& child) {
    MenuItem it;
    it.label_ = label;
    it.kind_ = MenuItemKind::Submenu;
    it.child_ = &child;
    return it;
}

} // namespace cui
