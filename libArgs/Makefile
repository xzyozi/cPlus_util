# ファイル名     : Makefile
# 概要           : libArgs（コマンドライン引数解析ライブラリ）のビルド定義
#                  構成ルールは docs/LIBRARY_STRUCTURE.md を参照
#
#   libArgs/
#   ├── libArgs/args.hpp, args.cpp  … ライブラリ本体
#   ├── main.cpp                    … デモ兼テストドライバ
#   ├── run_tests.sh                … ケース表を1ケースずつ実行し 良/否 を判定
#   ├── cases/                      … ケース表
#   └── generated/                  … obj・.a・実行ファイル・証跡・結果（make clean で削除）
#
# 例:
#   make          # generated/libArgs.a と generated/libArgsSample を作る
#   make lib      # generated/libArgs.a だけを作る
#   make clean    # generated/ を削除（証跡も消える）

CXX = g++
AR  = ar

CXXFLAGS = -std=c++17 -Wall -Wextra -Wconversion -g -I .

LIBNAME = libArgs
GENDIR  = generated
OBJDIR  = $(GENDIR)/obj
LIBRARY = $(GENDIR)/$(LIBNAME).a
TARGET  = $(GENDIR)/$(LIBNAME)Sample

LIB_SRCS = $(wildcard $(LIBNAME)/*.cpp)
APP_SRCS = main.cpp
LIB_OBJS = $(addprefix $(OBJDIR)/,$(LIB_SRCS:.cpp=.o))
APP_OBJS = $(addprefix $(OBJDIR)/,$(APP_SRCS:.cpp=.o))
HDRS     = $(wildcard $(LIBNAME)/*.hpp)

all: $(TARGET)

lib: $(LIBRARY)

$(LIBRARY): $(LIB_OBJS)
	@mkdir -p $(dir $@)
	@rm -f $@
	$(AR) rcs $@ $(LIB_OBJS)

$(TARGET): $(APP_OBJS) $(LIBRARY)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -o $@ $(APP_OBJS) $(LIBRARY)

$(OBJDIR)/%.o: %.cpp $(HDRS)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c $< -o $@

# 生成物（obj・.a・実行ファイル・証跡・結果）を削除する
clean:
	@rm -rf $(GENDIR)

.PHONY: all lib clean

##################################### EOF ######################################
