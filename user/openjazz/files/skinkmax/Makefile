# OpenJazz for Skink Max: the game (CMakeLists.txt's sources, as on Linux,
# without psmplug), with skinkmax/'s surfaces in place of SDL's and its
# music on libmikmod. Run from the tree's top:
#   make -f skinkmax/Makefile CXX="..." CXXFLAGS="..." LDFLAGS="..."

CC       ?= cc
CXX      ?= c++
CFLAGS   ?= -O2
CXXFLAGS ?= -O2
LDFLAGS  ?=

PORT  := skinkmax
BUILD := build-skinkmax

VERSION  := 20260301
DATE     := 2026-03-01
DATAPATH ?= /usr/share/games/openjazz

# libskinkmax-sdl's SDL 2 in place of SDL's, with skinkmax/'s surfaces;
# CMakeLists.txt's options: no resizing or window, the network game on
# sockets, no scaling, no Episode 2
PKG_CONFIG ?= pkg-config
CPPFLAGS := -I$(PORT) $(shell $(PKG_CONFIG) --cflags skinkmax-sdl2) -Isrc \
	-Iext/argparse -Iext/miniz -Iext/stb \
	-DNDEBUG -DOJ_SDL2 -DSKINKMAX -DNO_RESIZE -DFULLSCREEN_ONLY \
	-DUSE_SOCKETS -DMINIZ_NO_ARCHIVE_APIS -DDATAPATH='"$(DATAPATH)"'
LDLIBS += $(shell $(PKG_CONFIG) --libs skinkmax-sdl2) -lmikmod -lpthread -lm

GAME_SRCS := \
	src/game/clientgame.cpp \
	src/game/game.cpp \
	src/game/gamemode.cpp \
	src/game/localgame.cpp \
	src/game/servergame.cpp \
	src/io/controls.cpp \
	src/io/file.cpp \
	src/io/gfx/anim.cpp \
	src/io/gfx/font.cpp \
	src/io/gfx/paletteeffects.cpp \
	src/io/gfx/sprite.cpp \
	src/io/gfx/video.cpp \
	src/io/log.cpp \
	src/io/network.cpp \
	src/io/sound.cpp \
	src/level/level.cpp \
	src/level/movable.cpp \
	src/main.cpp \
	src/menu/filemenu.cpp \
	src/menu/gamemenu.cpp \
	src/menu/mainmenu.cpp \
	src/menu/menu.cpp \
	src/menu/plasma.cpp \
	src/menu/setupmenu.cpp \
	src/platforms/platform_interface.cpp \
	src/platforms/xdg.cpp \
	src/player/player.cpp \
	src/setup.cpp \
	src/util.cpp \
	src/version.cpp \
	src/jj1/jj1episodeutils.cpp \
	src/jj1/bonuslevel/jj1bonuslevel.cpp \
	src/jj1/bonuslevel/jj1bonuslevelplayer.cpp \
	src/jj1/level/jj1bird.cpp \
	src/jj1/level/jj1levelplayer.cpp \
	src/jj1/level/jj1levelplayerframe.cpp \
	src/jj1/level/event/jj1bridge.cpp \
	src/jj1/level/event/jj1event.cpp \
	src/jj1/level/event/jj1guardians.cpp \
	src/jj1/level/event/jj1standardevent.cpp \
	src/jj1/level/jj1bullet.cpp \
	src/jj1/level/jj1demolevel.cpp \
	src/jj1/level/jj1level.cpp \
	src/jj1/level/jj1levelframe.cpp \
	src/jj1/level/jj1levelload.cpp \
	src/jj1/planet/jj1planet.cpp \
	src/jj1/save/jj1save.cpp \
	src/jj1/scene/jj1scene.cpp \
	src/jj1/scene/jj1sceneload.cpp \
	ext/argparse/argparse.cpp \
	ext/miniz/miniz.cpp \
	ext/stb/stb_rect_pack.cpp
PORT_CXX_SRCS := $(PORT)/music_mikmod.cpp
PORT_C_SRCS   := $(PORT)/video.c

OBJS := $(addprefix $(BUILD)/,$(GAME_SRCS:.cpp=.o) $(PORT_CXX_SRCS:.cpp=.o) \
	$(PORT_C_SRCS:.c=.o))

$(BUILD)/openjazz: $(OBJS)
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

# CMakeLists.txt's version and links
$(BUILD)/src/version.o: CPPFLAGS += -DOJ_VERSION='"$(VERSION)"' -DOJ_DATE='"$(DATE)"'
$(BUILD)/src/main.o: CPPFLAGS += -DOJ_URL='"http://alister.eu/jazz/oj/"' \
	-DOJ_BUGREPORT='"https://github.com/AlisterT/openjazz/issues"'

$(BUILD)/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -std=c++14 -c $< -o $@

$(BUILD)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) -std=gnu99 -Wall -c $< -o $@

clean:
	rm -rf $(BUILD)

.PHONY: clean
