#ifndef LIBGDB_GDB_PROBE_HPP
#define LIBGDB_GDB_PROBE_HPP

// ============================================================
// libGdb 共通: GDB 観測点マーカー（型非依存・対象非依存）
// version: 2
//   1: 初版
//   2: volatile の位置を直した（"volatile const char *l" は「volatile な文字を指すポインタ」で、
//      変数 l 自体は volatile ではなく、最適化で消えていた。変数自体を volatile にする）
//
// 観測対象を「値」としてこのマーカーに渡す。テンプレートなので型は
// 自動推論され、対象が変わってもマーカーは書き直さなくてよい。
// 観測変数がマーカー自身のフレームに存在するため、GDB 側で up は不要。
//
// これにより、生成する .gdb は対象に依存せず
//     rbreak ^gdb_probe
//     p value
// だけで済む（メンバ名の列挙が不要 = ハードコード排除）。
//
// 使い方（ドライバ・試験コード側）:
//     std::vector<Foo> out;
//     readSomething(key, out);
//     gdb_probe("out_dump", out);   // ここで停止。value=out が見える
//
// 生成される .gdb（run_tests.sh --gdb が generated/probe.gdb に出力・対象非依存）:
//     rbreak ^gdb_probe
//     commands
//       silent
//       printf "\n[GDB] === probe: %s ===\n", label
//       p value          // value を丸ごと GDB のネイティブ表示で出力
//       continue
//     end
//
// 注意:
//   - テンプレートはインスタンス化されて初めて実体が出る。各対象で実際に
//     gdb_probe(...) を呼べば実体が生成され、noinline で関数として残る。
//   - rbreak ^gdb_probe は各インスタンスへ pending で一括適用できる
//     （set breakpoint pending on を .gdb 側で有効化済み）。
// ============================================================

template <typename T>
__attribute__((noinline)) void gdb_probe(const char *label, const T &value)
{
    // label と value のアドレスを volatile な変数へ書き込む。volatile への書き込みは副作用なので、
    // 最適化（-O2 など）でも、この関数と呼び出しが消えず、マーカー自身のフレームに value が残る。
    // 注意: "volatile const char *l" は「volatile な文字を指すポインタ」で、l 自体は volatile ではない。
    // 変数自体を volatile にするには、"const char *volatile l" と書く。
    const char *volatile l = label;
    const void *volatile v = static_cast<const void *>(&value);
    (void)l;
    (void)v;
}

#endif // LIBGDB_GDB_PROBE_HPP
