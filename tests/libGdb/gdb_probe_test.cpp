// libGdb のモジュールテスト
//
// gdb_probe は gdb で止めて値を見るための観測点で、実行時の動作は持たない。
// ここでは「任意の型で呼び出せること」「値を変更しないこと」「型ごとにアドレスを取れること」
// を確認する。gdb での表示は libGdb/run_tests.sh
// --gdb（サンプルのケース表テスト）で、最適化したときの残り方は
// tests/libGdb/probe_build_check.sh で確認する。
#include <map>
#include <string>
#include <vector>

#include "doctest/doctest.h"
#include "libGdb/gdb_probe.hpp"
#include "libGdb/gdb_probe.hpp" // インクルードガードの確認（2回読み込んでもよい）

namespace {

struct Record {
  int id;
  char code[8];
};

} // namespace

TEST_CASE("gdb_probe: "
          "組み込み型・文字列・コンテナ・構造体で呼び出せ、値を変更しない") {
  int number = 42;
  double ratio = 1.5;
  std::string text = "abc";
  std::vector<int> values{1, 2, 3};
  std::map<std::string, int> table{{"a", 1}};
  Record record = {7, "X01"};

  gdb_probe("number", number);
  gdb_probe("ratio", ratio);
  gdb_probe("text", text);
  gdb_probe("values", values);
  gdb_probe("table", table);
  gdb_probe("record", record);
  gdb_probe("literal", "literal");
  gdb_probe(nullptr, number);

  CHECK(number == 42);
  CHECK(ratio == doctest::Approx(1.5));
  CHECK(text == "abc");
  const std::vector<int> expectedValues{1, 2, 3};
  CHECK(values == expectedValues);
  CHECK(table.at("a") == 1);
  CHECK(record.id == 7);
  CHECK(std::string(record.code) == "X01");
}

TEST_CASE("gdb_probe: 型ごとに関数のアドレスを取れる") {
  // アドレスを取ると、最適化の有無に関係なく型ごとの実体が作られる。ここで確認できるのは
  // 「型ごとに別の関数として扱える」ことだけで、呼び出しが最適化で消えないことは確認していない。
  // 呼び出しが残り、gdb で止まって値が出ることは、次の2つで確認する。
  //   - tests/libGdb/probe_build_check.sh（-O0 と -O2 でビルドし、nm と gdb で確認する）
  //   - libGdb/run_tests.sh --gdb（観測点で止まらなければ「否」）
  void (*probeInt)(const char *, const int &) = &gdb_probe<int>;
  void (*probeVector)(const char *, const std::vector<int> &) =
      &gdb_probe<std::vector<int>>;

  CHECK(nullptr != probeInt);
  CHECK(nullptr != probeVector);

  const int value = 3;
  probeInt("via_pointer", value);
  CHECK(value == 3);
}
