# Chocolate Keen for Skink Max, one episode (EPISODE=1, 2 or 3, Keen 1 by
# default), with libskinkmax-sdl's SDL 2 and the video types the game
# names (SDL_video.h): the game's sources, less the launcher (ui/) and
# gfx.c's SDL window, with the Skink Max platform
# (src/platform/skinkmax/: the console and sound, on libskinkmax and the
# GUS) and display (src/render/gfx_skinkmax.c). Run from this directory:
#   make EPISODE=2 CC="..." CFLAGS="..." LDFLAGS="..."

CC      ?= cc
CFLAGS  ?= -O2
LDFLAGS ?=
PKG_CONFIG ?= pkg-config

EPISODE ?= 1
GAME := keen$(EPISODE)

SRC := ../../src
OBJ := obj

# The game's files under its own directory, not GAMEDATA/KEEN<n>/
DEFS := -DSKINKMAX -DSKINKMAX_GAME='"$(GAME)"' \
	-DCHOCOLATE_KEEN_CONFIG_SPECIFIC_EPISODE=$(EPISODE) \
	-DCHOCOLATE_KEEN_IS_EPISODE$(EPISODE)_ENABLED \
	-DKEEN1_GAMEDATA_PREFIX_WITH_SLASH='""' \
	-DKEEN2_GAMEDATA_PREFIX_WITH_SLASH='""' \
	-DKEEN3_GAMEDATA_PREFIX_WITH_SLASH='""'
CPPFLAGS := -I$(SRC) -I. $(shell $(PKG_CONFIG) --cflags skinkmax-sdl2) \
	$(DEFS)
# gnu99 for the platform's POSIX and Linux calls (upstream: c99)
STD := -std=gnu99
LDLIBS += $(shell $(PKG_CONFIG) --libs skinkmax-sdl2) -lgus -lpthread

SOURCES := app/chocolate-keen.c \
	decompression/imageRLE.c \
	engine/engine.c engine/engine_audio.c engine/engine_config.c \
	engine/engine_io.c engine/engine_loader.c engine/engine_timing.c \
	game/enemies.c game/episode_constants.c game/gameplay.c game/menus.c \
	game/physics.c game/ui.c game/worldmap.c \
	input/actions.c input/input.c input/input_default_mappings.c \
	input/input_keys.c input/input_names.c \
	render/gfx.c render/gfx_skinkmax.c render/memdata.c \
	third_party/cgenius/fileio/lz.c \
	third_party/cgenius/fileio/compression/CRLE.c \
	third_party/cgenius/fileio/compression/Cunlzexe.c \
	episodes/episode$(EPISODE).c episodes/episode$(EPISODE)_engine.c \
	episodes/episode$(EPISODE)_memdata.c \
	platform/skinkmax/platform_skinkmax.c

OBJS := $(addprefix $(OBJ)/,$(SOURCES:.c=.o))

chocolate-keen$(EPISODE): $(OBJS)
	$(CC) $(CFLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(OBJ)/%.o: $(SRC)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(STD) $(CFLAGS) -c $< -o $@

clean:
	rm -rf $(OBJ) chocolate-keen1 chocolate-keen2 chocolate-keen3

.PHONY: clean
