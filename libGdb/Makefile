# ファイル名     : Makefile
# 概要           : libGdb sample（インメモリのデータ検索）のビルド定義
#                  構成ルールは docs/LIBRARY_STRUCTURE.md を参照
#
#   libGdb/
#   ├── libGdb/gdb_probe.hpp           … 共有資産の正本（ヘッダのみ。各テストへコピーして使う）
#   ├── main.cpp / sampleTarget.*      … sample のドライバと試験対象
#   ├── run_tests.sh                   … ケース表を1ケースずつ実行し 良/否 を判定
#   ├── make_summary.sh                … 証跡をケースごとの一覧（summary.html）にまとめる
#   ├── cases/                         … ケース表
#   └── generated/                     … obj・実行ファイル・証跡・結果（make clean で削除）
#
# 本ライブラリはヘッダのみのため、lib ターゲット（.a の作成）は持たない。
# 本 sample は業務ライブラリに依存しない（標準ライブラリのみ）。
# 実ライブラリを使うテストは sclComBatTest の Makefile を雛形にする。
#
# 例:
#   make          # generated/libGdbSample を作る
#   make clean    # generated/ を削除（証跡も消える）

CXX = g++

# 観測点関数を確実に残すため -O0（-finline-functions は付けない）
CXXFLAGS = -g3 -O0 -std=c++11 -Wall -Wextra -Wconversion -I .

LIBNAME = libGdb
GENDIR  = generated
OBJDIR  = $(GENDIR)/obj
TARGET  = $(GENDIR)/$(LIBNAME)Sample

APP_SRCS = main.cpp sampleTarget.cpp
APP_OBJS = $(addprefix $(OBJDIR)/,$(APP_SRCS:.cpp=.o))
HDRS     = $(wildcard *.hpp) $(wildcard $(LIBNAME)/*.hpp)

all: $(TARGET)

$(TARGET): $(APP_OBJS)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -o $@ $(APP_OBJS)

$(OBJDIR)/%.o: %.cpp $(HDRS)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c $< -o $@

# 生成物（obj・実行ファイル・証跡・結果）を削除する
clean:
	@rm -rf $(GENDIR)

.PHONY: all clean

##################################### EOF ######################################
