# ファイル名     : Makefile
# 概要           : libTemplate（新規 libXxx 作成用の動く雛形）のビルド定義
#                  構成ルールは docs/LIBRARY_STRUCTURE.md を参照
#
#   libTemplate/
#   ├── libTemplate/template.hpp, template.cpp  … ライブラリ本体
#   ├── main.cpp                                … 最小サンプル
#   ├── AGENTS.md                               … エージェント向け作業規則
#   ├── README.md                               … 利用・仕様ドキュメント
#   └── generated/                              … obj・.a・実行ファイル（make clean で削除）
#
# 例:
#   make          # generated/libTemplate.a と generated/libTemplateSample を作る
#   make lib      # generated/libTemplate.a だけを作る
#   make clean    # generated/ を削除

CXX = g++
AR  = ar

CXXFLAGS = -std=c++17 -Wall -Wextra -Wconversion -g -I .

LIBNAME = libTemplate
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

# 生成物（obj・.a・実行ファイル）を削除する
clean:
	@rm -rf $(GENDIR)

.PHONY: all lib clean

##################################### EOF ######################################
