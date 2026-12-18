# Abuse for Skink Max: the game, jfaudiolib (the shared library) for its
# sound and music, and skinkmax/ in place of src/sdlport's SDL parts, on
# libskinkmax. Run from the tree's top:
#   make -f skinkmax/Makefile CC="..." CXX="..." CFLAGS="..." CXXFLAGS="..."

CC       ?= cc
CXX      ?= c++
CFLAGS   ?= -O3 -flto
CXXFLAGS ?= -O3 -flto
LDFLAGS  ?=
PKG_CONFIG ?= pkg-config

SRC   := src
PORT  := skinkmax
BUILD := build-skinkmax

ASSETDIR ?= /usr/share/games/abuse

# skinkmax/ first: its config.h, as CMake would make it
GAME_CPPFLAGS := -I$(PORT) -I$(SRC) -I$(SRC)/imlib -I$(SRC)/lisp \
	-I$(SRC)/net -I$(SRC)/sdlport $(shell $(PKG_CONFIG) --cflags jfaudiolib) \
	-DHAVE_CONFIG_H -DSKINKMAX -DNO_CHECK \
	-DPACKAGE_NAME='"abuse"' -DPACKAGE_VERSION='"0.9"' \
	-DASSETDIR='"$(ASSETDIR)"'
# C++14: upstream's code has C++17's removed register; and narrowing in
# braces, an error in clang. Its Lisp calls methods on nil, a null
# pointer, which check for it (LObject::Eval's ptr_is_null(this)): checks
# clang deletes, as this can't be null, without the last flag
UPSTREAM_CXXFLAGS := -std=gnu++14 -Wno-narrowing -fno-strict-aliasing -w \
	-fno-delete-null-pointer-checks
LDLIBS += $(shell $(PKG_CONFIG) --libs jfaudiolib) -lskinkmax -lpthread -lm

GAME_SRCS := $(wildcard $(SRC)/*.cpp $(SRC)/imlib/*.cpp $(SRC)/lisp/*.cpp \
	$(SRC)/net/*.cpp) \
	$(SRC)/lol/matrix.cpp $(SRC)/lol/timer.cpp $(SRC)/ui/volumewindow.cpp \
	$(addprefix $(SRC)/sdlport/,jdir.cpp setup.cpp hmi.cpp timing.cpp)
PORT_CXX_SRCS := video event sound joystick errorui

OBJS := $(patsubst $(SRC)/%.cpp,$(BUILD)/game/%.o,$(GAME_SRCS)) \
	$(addprefix $(BUILD)/port/,$(addsuffix .o,$(PORT_CXX_SRCS)))

$(BUILD)/abuse: $(OBJS)
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(BUILD)/game/%.o: $(SRC)/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(GAME_CPPFLAGS) $(CXXFLAGS) $(UPSTREAM_CXXFLAGS) -c $< -o $@

$(BUILD)/port/%.o: $(PORT)/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(GAME_CPPFLAGS) $(CXXFLAGS) -Wall -c $< -o $@

clean:
	rm -rf $(BUILD)

.PHONY: clean
