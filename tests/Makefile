# ファイル名     : Makefile
# 概要           : 各ライブラリの自動テスト（doctest）のビルドと実行
#                  構成ルールは docs/LIBRARY_STRUCTURE.md を参照
#
#   tests/
#   ├── Makefile                 … このファイル
#   ├── doctest_main.cpp         … doctest の main（全テスト共通）
#   ├── third_party/doctest/     … doctest（git submodule。v2.5.3 に固定）
#   ├── libMenu/*_test.cpp       … libMenu のテスト
#   └── generated/               … obj・テストの実行ファイル（make clean で削除）
#
# テストはライブラリの .a（make -C ../libXxx lib で作る）をリンクして作る。
# ライブラリのディレクトリにはテスト用のファイルを置かない。
#
# 例:
#   make            # 全ライブラリのテストを作って実行する（CI はこの形で呼ぶ）
#   make libMenu    # libMenu のテストだけを作って実行する
#   make clean      # generated/ を削除
#
# 実行ファイルへ doctest のオプションを渡す例:
#   ./generated/libMenuTest -tc='*Navigator*'   # テストケース名で絞り込む

CXX = g++

DOCTEST_DIR = third_party/doctest
DOCTEST_HDR = $(DOCTEST_DIR)/doctest/doctest.h

# doctest の警告を出さないよう -isystem で読み込む
COMMON_FLAGS = -Wall -Wextra -Wconversion -g -isystem $(DOCTEST_DIR)

GENDIR = generated
OBJDIR = $(GENDIR)/obj

all: test

test: libMenu

# ---------------------------------------------------------------------------
# libMenu（C++17）
#   ライブラリを追加するときは、このブロックを複製して名前を置き換え、
#   test ターゲットの依存に追加する。
# ---------------------------------------------------------------------------
LIBMENU_DIR   = ../libMenu
LIBMENU_LIB   = $(LIBMENU_DIR)/generated/libMenu.a
LIBMENU_FLAGS = -std=c++17 $(COMMON_FLAGS) -I $(LIBMENU_DIR)
LIBMENU_HDRS  = $(wildcard $(LIBMENU_DIR)/libMenu/*.hpp)
LIBMENU_SRCS  = $(wildcard libMenu/*_test.cpp)
LIBMENU_OBJS  = $(OBJDIR)/libMenu/doctest_main.o \
                $(addprefix $(OBJDIR)/,$(LIBMENU_SRCS:.cpp=.o))
LIBMENU_BIN   = $(GENDIR)/libMenuTest

libMenu: $(LIBMENU_BIN)
	./$(LIBMENU_BIN)

$(LIBMENU_BIN): $(LIBMENU_OBJS) $(LIBMENU_LIB)
	@mkdir -p $(dir $@)
	$(CXX) -o $@ $(LIBMENU_OBJS) $(LIBMENU_LIB)

$(OBJDIR)/libMenu/doctest_main.o: doctest_main.cpp $(DOCTEST_HDR)
	@mkdir -p $(dir $@)
	$(CXX) $(LIBMENU_FLAGS) -c $< -o $@

$(OBJDIR)/libMenu/%.o: libMenu/%.cpp $(LIBMENU_HDRS) $(DOCTEST_HDR)
	@mkdir -p $(dir $@)
	$(CXX) $(LIBMENU_FLAGS) -c $< -o $@

# .a の更新要否はライブラリ側の Makefile が判断する
$(LIBMENU_LIB): FORCE
	$(MAKE) -C $(LIBMENU_DIR) lib

# ---------------------------------------------------------------------------

# submodule を取得していない場合に、手順を表示して止める
$(DOCTEST_HDR):
	@echo "doctest がありません: $(DOCTEST_HDR)" >&2
	@echo "リポジトリのルートで git submodule update --init を実行してください" >&2
	@exit 1

# 生成物（obj・テストの実行ファイル）を削除する。ライブラリ側の generated/ は削除しない
clean:
	@rm -rf $(GENDIR)

FORCE:

.PHONY: all test libMenu clean FORCE

##################################### EOF ######################################
