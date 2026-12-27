#ifndef LIBTEMPLATE_TEMPLATE_HPP
#define LIBTEMPLATE_TEMPLATE_HPP

#include <string>

namespace tmpl {

/// 雛形関数。新しい libXxx を作るときは名前空間・ヘッダガード・API を置き換える。
/// name が空文字の場合は既定の対象名 "world" を使う。
std::string formatGreeting(const std::string& name);

} // namespace tmpl

#endif // LIBTEMPLATE_TEMPLATE_HPP
