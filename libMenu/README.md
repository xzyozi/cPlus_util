# libMenu CUI メニューライブラリ（sample）

番号入力で階層メニューをたどる、対話式ツールの入口用ライブラリ。メニューの表示、入力の
受け付け、サブメニューへの移動と戻り、入力履歴の記録を `Navigator` が受け持つ。

> 以前同梱していた `Tokenizer` は [libTokenizer](../libTokenizer/README.md) へ分離した（Issue #33 の 5）。

## 実行環境

- Linux + g++ 8 以降 + make（外部ライブラリには依存しない。C++17）
- `menu.cpp` には Windows（`_WIN32`）向けの分岐もあるが、Makefile は Linux 前提

## ディレクトリ構成

```text
libMenu/
├── README.md
├── Makefile            # ビルド。出力は generated/
├── main.cpp            # デモ。Search / Settings / Tools のメニューを組み立てて実行する
├── libMenu/            # ライブラリ本体（利用側へ渡すのはここだけ）
│   ├── menu.hpp/.cpp       # Menu、Navigator、InputLog、ActionContext（namespace cui）
│   └── menuItem.hpp/.cpp   # MenuItem、Action（namespace cui）
└── generated/          # obj・.a・実行ファイル。管理外（make clean で削除）
```

構成のルールは [ライブラリ構成ルール](../docs/LIBRARY_STRUCTURE.md) に従う。

## 使い方

```bash
cd libMenu
make                        # generated/libMenu.a と generated/libMenuSample を作る
make lib                    # generated/libMenu.a だけを作る
./generated/libMenuSample   # メニューを表示して入力を待つ（0 で戻る、ルートで 0 なら終了）
make clean                  # generated/ を削除
```

モジュールテストはリポジトリ直下の `tests/libMenu/` にある。リポジトリのルートで
`make -C tests libMenu` を実行する（doctest の submodule が必要）。

表示例:

```text
    === Main ===
    1) Search Menu
    2) Settings Menu
    3) Tools Menu
    4) About
    5) Help
    0) 終了
  番号を入力してください:
```

## 操作の仕様

- `1`〜`N` で項目を選ぶ。`0` はサブメニューでは `戻る`、ルートでは `終了` になる。
- 入力は1行ずつ読み、先頭の整数を選択番号とする。整数として読めない入力と範囲外の番号は
  不正として扱い、メッセージを出して同じメニューを再表示する。
- Action 項目は `ActionContext&` を受け取る `void` 関数を実行した後、同じメニューに戻る。
- Action 内で `std::exception` が送出された場合はメッセージを出してメニューに戻り、
  その入力の履歴は `error` として1件だけ記録する。それ以外の例外は捕捉しない。
- 標準入力が EOF になったら終了する。
- 見出しにはパンくず（`Main > Search` など）を表示する。
- サブメニューで循環参照（すでに表示経路に含まれる `Menu` への遷移）を検出した場合は、
  遷移を防いで警告メッセージを出し、履歴に `error` を記録する。

## プログラムからの使い方

利用側では `-I <libMenu のディレクトリ>` を指定して `#include "libMenu/menu.hpp"` と書き、
`libMenu/*.cpp` を一緒にビルドするか、`make lib` で作った `generated/libMenu.a` をリンクする。

```cpp
#include "libMenu/menu.hpp"
using namespace cui;

void hello(ActionContext& ctx) {
    ctx.out << "hello\n";
    ctx.recordLog("hello-done", "ok"); // 任意: 履歴へ詳細を記録するフック
}

int main() {
    Menu root("Main");
    Menu sub("Sub");

    root.add(MenuItem::submenuItem("Sub Menu", sub));   // sub は参照で保持される
    root.add(MenuItem::actionItem("Hello", &hello));
    sub.add(MenuItem::actionItem("Hello", [](ActionContext& ctx) {
        ctx.out << "in sub\n";
    }));

    Navigator nav;          // 既定は std::cout / std::cin。テストでは任意のストリームを渡せる
    nav.run(root);
    nav.showHistory();      // 入力履歴を表示
    return 0;
}
```

### MenuItem の作り方

`MenuItem` はファクトリ関数でだけ作れ、生成後は `label()` / `kind()` / `action()` / `child()`
で読み取り専用に参照できる。

| 関数                        | 内容                                                                 |
| --------------------------- | -------------------------------------------------------------------- |
| `actionItem(label, fn)`     | 選ぶと `fn`（`std::function<void(ActionContext&)>`）を実行する       |
| `submenuItem(label, child)` | 選ぶと `child` のメニューへ移る                                      |

`submenuItem` は子メニューをポインタで持つだけで、所有しない。子の `Menu` は、`Navigator::run`
が終わるまで生存させること。子メニューへの項目追加は、`submenuItem` を作った後でもよい。

### ActionContext

| メンバ        | 内容                                                                    |
| ------------- | ----------------------------------------------------------------------- |
| `out` / `in`  | `Navigator` が使用している入出力ストリーム（テスト時の差し替えに連動）  |
| `menuPath`    | 選択時のメニューのパンくず                                              |
| `choiceIndex` | 選択番号                                                                |
| `label`       | 選択した項目の表示名                                                    |
| `recordLog`   | `Action` 内の詳細操作や処理結果を履歴へ追記するコールバック（実行中に呼ばれた順で `Action` 自身の `ok`/`error` より先に記録される。`Action` 実行中のみ有効） |

### 入力履歴

`Navigator::logs()` で `InputLogEntry` の一覧を取得できる。`showHistory()` は表形式で出力する。
履歴件数に上限はない（長時間動作する場合は呼び出し側で管理する）。
表のパンくずの列は表示幅 24 桁に揃え、超える分は先頭と末尾を残して中間を `...` で省略する
（例: `Main > ... > Tokyo`）。表示幅は、1バイト文字を1桁、それ以外（日本語など）を2桁として数える近似。
行末には `項目: <label>`（空文字のときは `-`）を切り詰めずに出力する。

| 項目          | 内容                                                                     |
| ------------- | ------------------------------------------------------------------------ |
| `timestamp`   | 記録した時刻                                                             |
| `menuPath`    | 入力を受けたメニューのパンくず（`0` で戻った場合も戻る前のもの）         |
| `rawInput`    | 入力した行そのまま                                                       |
| `choiceIndex` | 選択番号。不正な入力は `Navigator::kInvalidInput`（`-999`）              |
| `status`      | `ok` / `invalid` / `error`（例外時1件のみ記録）                          |
| `label`       | 選択した項目の表示名（`0` は `戻る` / `終了`、無効入力は空文字）         |

## 制約

- 入力は番号のみ。キー操作やカーソル移動には対応しない。
- 子メニューは所有されないため、生存期間は呼び出し側で管理する。
- スレッドセーフではない。
