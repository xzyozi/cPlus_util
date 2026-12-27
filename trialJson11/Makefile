# ファイル名     : Makefile
# 概要           : trialJson11（dropbox/json11）単体検証テストのビルド定義
#                  libGdb を雛形に構成（json11.hpp / json11.cpp 本体は無編集）
#
#   trialJson11/
#   ├── libGdb/gdb_probe.hpp           … libGdb から無変更でコピーした観測点ヘッダ
#   ├── json11.hpp / json11.cpp        … 試験対象本体（無編集）
#   ├── main.cpp                       … テストドライバ
#   ├── run_tests.sh                   … ケース表を1ケースずつ実行し 良/否 を判定
#   ├── make_summary.sh                … 証跡をケースごとの一覧（summary.html）にまとめる
#   ├── cases/*.tsv                    … ケース表（parse / api / edge）
#   └── generated/                     … obj・実行ファイル・証跡・結果（make clean で削除）
#
# 例:
#   make          # generated/trialJson11Sample を作る
#   make clean    # generated/ を削除（証跡も消える）

CXX = g++

# 観測点関数を確実に残すため -O0（-finline-functions は付けない）
# GCC 13+ の <cstdint> include 不足を、対象本体を無編集のまま -include cstdint で吸収する
CXXFLAGS = -g3 -O0 -std=c++11 -Wall -Wextra -Wconversion -include cstdint -I .

LIBNAME = trialJson11
GENDIR  = generated
OBJDIR  = $(GENDIR)/obj
TARGET  = $(GENDIR)/$(LIBNAME)Sample

APP_SRCS = main.cpp json11.cpp
APP_OBJS = $(addprefix $(OBJDIR)/,$(APP_SRCS:.cpp=.o))
HDRS     = $(wildcard *.hpp) $(wildcard libGdb/*.hpp)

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
