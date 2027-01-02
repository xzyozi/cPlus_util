# ファイル名     : Makefile
# 概要           : 各ライブラリのモジュールテスト（doctest）のビルドと実行
#                  構成ルールは docs/LIBRARY_STRUCTURE.md を参照
#
#   tests/
#   ├── Makefile                 … このファイル
#   ├── doctest_main.cpp         … doctest の main（全テスト共通）
#   ├── third_party/doctest/     … doctest（git submodule。v2.5.3 に固定）
#   ├── libXxx/*_test.cpp        … ライブラリごとのテスト
#   └── generated/               … obj・テストの実行ファイル（make clean で削除）
#
# テストはライブラリの .a（make -C ../libXxx lib で作る）をリンクして作る。
# ヘッダのみのライブラリ（libGdb）は -I の指定だけで作る。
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
COMMON_FLAGS = -Wall -Wextra -Wconversion -g -O0 -isystem $(DOCTEST_DIR)

GENDIR = generated
OBJDIR = $(GENDIR)/obj

# テスト対象のライブラリ。追加するときは、ここ・ASAN_LIBS・下の $(eval ...) に1行ずつ足す
TEST_LIBS = libArgs libConf libGdb libMenu libTemplate libTokenizer
ASAN_LIBS = libArgs libConf libMenu libTemplate libTokenizer
ASAN_CXX  = g++ -fsanitize=address,undefined -fno-omit-frame-pointer

all: test

test: $(TEST_LIBS)

# ---------------------------------------------------------------------------
# ライブラリ1件分の規則
#   $(1): ライブラリ名（例: libMenu）
#   $(2): -std の値（ライブラリの対応標準に合わせる。例: c++17）
#   $(3): .a を作るか（yes: make -C ../$(1) lib で作ってリンクする / no: ヘッダのみ）
# ---------------------------------------------------------------------------
define LIB_TEST
$(1)_DIR   = ../$(1)
$(1)_FLAGS = -std=$(2) $$(COMMON_FLAGS) -I $$($(1)_DIR)
$(1)_HDRS  = $$(wildcard $$($(1)_DIR)/$(1)/*.hpp)
$(1)_SRCS  = $$(wildcard $(1)/*_test.cpp)
$(1)_OBJS  = $$(OBJDIR)/$(1)/doctest_main.o $$(addprefix $$(OBJDIR)/,$$($(1)_SRCS:.cpp=.o))
$(1)_BIN   = $$(GENDIR)/$(1)Test

ifeq ($(3),yes)
$(1)_LIB = $$($(1)_DIR)/generated/$(1).a

# .a の更新要否はライブラリ側の Makefile が判断する
$$($(1)_LIB): FORCE
	$$(MAKE) -C $$($(1)_DIR) lib
else
$(1)_LIB =
endif

$(1): $$($(1)_BIN)
	./$$($(1)_BIN)

$$($(1)_BIN): $$($(1)_OBJS) $$($(1)_LIB)
	@mkdir -p $$(dir $$@)
	$$(CXX) -o $$@ $$($(1)_OBJS) $$($(1)_LIB)

$$(OBJDIR)/$(1)/doctest_main.o: doctest_main.cpp $$(DOCTEST_HDR)
	@mkdir -p $$(dir $$@)
	$$(CXX) $$($(1)_FLAGS) -c $$< -o $$@

$$(OBJDIR)/$(1)/%.o: $(1)/%.cpp $$($(1)_HDRS) $$(DOCTEST_HDR)
	@mkdir -p $$(dir $$@)
	$$(CXX) $$($(1)_FLAGS) -c $$< -o $$@
endef

$(eval $(call LIB_TEST,libArgs,c++17,yes))
$(eval $(call LIB_TEST,libConf,c++11,yes))
$(eval $(call LIB_TEST,libGdb,c++11,no))
$(eval $(call LIB_TEST,libMenu,c++17,yes))
$(eval $(call LIB_TEST,libTemplate,c++17,yes))
$(eval $(call LIB_TEST,libTokenizer,c++17,yes))

# libGdb: run_tests.sh の回帰テストと、gdb_probe の最適化時の確認
#   run_tests_regression.sh … bash。ドライバと gdb をスタブにするので g++・gdb は不要
#   probe_build_check.sh    … g++ と nm が必要（gdb があれば gdb での確認も行う）
libGdb: libGdb_runner
libGdb_unit: $(libGdb_BIN)
	./$(libGdb_BIN)
libGdb_runner:
	bash libGdb/run_tests_regression.sh
	bash libGdb/check_probe_version_test.sh
	bash libGdb/probe_build_check.sh

# ---------------------------------------------------------------------------

# submodule を取得していない場合に、手順を表示して止める
$(DOCTEST_HDR):
	@echo "doctest がありません: $(DOCTEST_HDR)" >&2
	@echo "リポジトリのルートで git submodule update --init を実行してください" >&2
	@exit 1

# サニタイザ（ASan + UBSan）実行時は、ライブラリ側 .a とテスト側生成物を必ずクリーン再ビルドする
asan-libGdb:
	rm -rf $(OBJDIR)/libGdb $(GENDIR)/libGdbTest
	$(MAKE) CXX="$(ASAN_CXX)" libGdb_unit

asan-%:
	$(MAKE) -C ../$* clean
	rm -rf $(OBJDIR)/$* $(GENDIR)/$*Test
	$(MAKE) CXX="$(ASAN_CXX)" $*

asan:
	@for lib in $(ASAN_LIBS); do \
		$(MAKE) asan-$$lib || exit 1; \
	done
	$(MAKE) asan-libGdb

# 生成物（obj・テストの実行ファイル）を削除する。ライブラリ側の generated/ は削除しない
clean:
	@rm -rf $(GENDIR)

FORCE:

.PHONY: all test $(TEST_LIBS) libGdb_unit libGdb_runner asan asan-libGdb clean FORCE

##################################### EOF ######################################
