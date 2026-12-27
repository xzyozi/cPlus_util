# ファイル名     : Makefile
# 概要           : trialJson11（dropbox/json11）単体検証テストのビルド定義
#
#   trialJson11/
#   ├── libGdb/gdb_probe.hpp           … libGdb からコピーした観測点ヘッダ（変更禁止）
#   ├── json11.hpp / json11.cpp        … 検証対象（dropbox/json11、編集しない）
#   ├── main.cpp                       … json11::Json::parse のドライバ
#   ├── run_tests.sh                   … ケース表を1ケースずつ実行し 良/否 を判定
#   ├── make_summary.sh                … 証跡をケースごとの一覧（summary.html）にまとめる
#   ├── cases/                         … ケース表（basic.tsv / edge.tsv）
#   └── generated/                     … obj・実行ファイル・証跡・結果（make clean で削除）
#
# 例:
#   make          # generated/trialJson11Sample を作る
#   make clean    # generated/ を削除（証跡も消える）

CXX = g++

# 観測点関数を確実に残すため -O0（-finline-functions は付けない）
CXXFLAGS = -g3 -O0 -std=c++11 -Wall -Wextra -Wconversion -I . -include cstdint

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
	$(CXX) -o $@ $(APP_OBJS)

$(OBJDIR)/%.o: %.cpp $(HDRS)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c $< -o $@

# 生成物（obj・実行ファイル・証跡・結果）を削除する
clean:
	@rm -rf $(GENDIR)

.PHONY: all clean

##################################### EOF ######################################
