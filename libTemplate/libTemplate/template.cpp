#include "template.hpp"

namespace tmpl {

std::string formatGreeting(const std::string& name) {
    if (name.empty()) {
        return "Hello, world!";
    }
    return "Hello, " + name + "!";
}

} // namespace tmpl
