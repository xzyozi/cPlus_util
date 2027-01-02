# ファイル名     : Makefile
# 概要           : libConf（設定ファイル管理ライブラリ）のビルド定義
#                  構成ルールは docs/LIBRARY_STRUCTURE.md を参照
#
#   libConf/
#   ├── libConf/conf.hpp, conf.cpp, confData.hpp  … ライブラリ本体
#   ├── main.cpp                                  … デモ
#   ├── config/                                   … デモが読み書きする設定ファイル
#   └── generated/                                … obj・.a・実行ファイル（make clean で削除）
#
# 例:
#   make          # generated/libConf.a と generated/libConfSample を作る
#   make lib      # generated/libConf.a だけを作る
#   make clean    # generated/ を削除

CXX = g++
AR  = ar

CXXFLAGS = -g3 -std=c++11 -Wall -Wextra -Wconversion -I .

LIBNAME = libConf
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

# 生成物（obj・.a・実行ファイル）を削除する。config/ は削除しない
clean:
	@rm -rf $(GENDIR)

.PHONY: all lib clean

##################################### EOF ######################################
