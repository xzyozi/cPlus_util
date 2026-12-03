// libGdb のモジュールテスト
//
// gdb_probe は gdb で止めて値を見るための観測点で、実行時の動作は持たない。
// ここでは「任意の型で呼び出せること」「値を変更しないこと」「関数の実体が残ること」
// を確認する。gdb での表示は libGdb/run_tests.sh
// --gdb（サンプルのケース表テスト）で確認する。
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

TEST_CASE("gdb_probe: 型ごとに関数の実体ができ、アドレスを取れる") {
  // rbreak ^gdb_probe で止めるには、各型の実体が関数として残っている必要がある
  void (*probeInt)(const char *, const int &) = &gdb_probe<int>;
  void (*probeVector)(const char *, const std::vector<int> &) =
      &gdb_probe<std::vector<int>>;

  CHECK(nullptr != probeInt);
  CHECK(nullptr != probeVector);

  const int value = 3;
  probeInt("via_pointer", value);
  CHECK(value == 3);
}
