# NXEngine-evo for Skink Max: the game, with skinkmax/ in place of SDL 2,
# SDL_mixer and SDL_image. Run from the tree's top:
#   make -f skinkmax/Makefile CC="..." CXX="..." CFLAGS="..." CXXFLAGS="..."
# giving build-skinkmax/cavestory, the game, and nxextract, which takes the data
# out of the freeware release's Doukutsu.exe, run in its folder

CC       ?= cc
CXX      ?= c++
CFLAGS   ?= -O2
CXXFLAGS ?= -O2
LDFLAGS  ?=

SRC   := src
PORT  := skinkmax
BUILD := build-skinkmax

DATADIR ?= /usr/share/games/cavestory/

# libskinkmax-sdl's SDL 2 in place of SDL's, with skinkmax/'s video,
# SDL_mixer and SDL_image; as CMake builds it for Linux, the data where
# it's installed
PKG_CONFIG ?= pkg-config
SDL_CPPFLAGS := -I$(PORT) $(shell $(PKG_CONFIG) --cflags skinkmax-sdl2)
GAME_CPPFLAGS := $(SDL_CPPFLAGS) -I. -Ideps -DSKINKMAX -DHAVE_UNIX_LIKE \
	-DDATADIR='"$(DATADIR)"'
# C++11, as upstream's CMakeLists.txt asks
UPSTREAM_CXXFLAGS := -std=gnu++11
LDLIBS += -lgus $(shell $(PKG_CONFIG) --libs skinkmax-sdl2) -lpng -lpthread -lm

# CMakeLists.txt's lists
GAME_SRCS := $(wildcard $(SRC)/[a-zA-Z]*.cpp $(SRC)/TextBox/[a-zA-Z]*.cpp \
	$(SRC)/ai/[a-zA-Z]*.cpp $(SRC)/ai/*/[a-zA-Z]*.cpp \
	$(SRC)/autogen/[a-zA-Z]*.cpp $(SRC)/common/[a-zA-Z]*.cpp \
	$(SRC)/endgame/[a-zA-Z]*.cpp $(SRC)/graphics/[a-zA-Z]*.cpp \
	$(SRC)/intro/[a-zA-Z]*.cpp $(SRC)/pause/[a-zA-Z]*.cpp \
	$(SRC)/siflib/[a-zA-Z]*.cpp $(SRC)/sound/[a-zA-Z]*.cpp \
	$(SRC)/i18n/[a-zA-Z]*.cpp $(SRC)/Utils/[a-zA-Z]*.cpp)
EXTRACT_SRCS := $(wildcard $(SRC)/extract/[a-zA-Z]*.cpp) \
	$(SRC)/common/misc.cpp $(SRC)/Utils/Logger.cpp $(SRC)/stagedata.cpp
PORT_SRCS := video mixer
# the Organya music on the Gravis Ultrasound, through libgus
PORT_CXX_SRCS := organya_gus

OBJS := $(patsubst $(SRC)/%.cpp,$(BUILD)/game/%.o,$(GAME_SRCS)) \
	$(addprefix $(BUILD)/port/,$(addsuffix .o,$(PORT_SRCS) $(PORT_CXX_SRCS)))
EXTRACT_OBJS := $(patsubst $(SRC)/%.cpp,$(BUILD)/game/%.o,$(EXTRACT_SRCS))

all: $(BUILD)/cavestory $(BUILD)/nxextract

$(BUILD)/cavestory: $(OBJS)
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(BUILD)/nxextract: $(EXTRACT_OBJS)
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $^ -o $@

$(BUILD)/game/%.o: $(SRC)/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(GAME_CPPFLAGS) $(CXXFLAGS) $(UPSTREAM_CXXFLAGS) -c $< -o $@

$(BUILD)/port/%.o: $(PORT)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(SDL_CPPFLAGS) $(CFLAGS) -std=gnu99 -Wall -c $< -o $@

$(BUILD)/port/%.o: $(PORT)/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(GAME_CPPFLAGS) $(CXXFLAGS) $(UPSTREAM_CXXFLAGS) -Wall -c $< -o $@

clean:
	rm -rf $(BUILD)

.PHONY: all clean
