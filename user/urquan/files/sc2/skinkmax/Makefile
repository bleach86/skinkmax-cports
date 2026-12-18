# The Ur-Quan Masters for Skink Max: the game, with libskinkmax-sdl and
# skinkmax/'s surfaces and picture in place of SDL 2. Run from sc2/:
#   make -f skinkmax/Makefile CC="..." CFLAGS="..." LDFLAGS="..."
# giving build-skinkmax/urquan

CC      ?= cc
CFLAGS  ?= -O2
LDFLAGS ?=

PORT  := skinkmax
BUILD := build-skinkmax

CONTENTDIR ?= /usr/share/games/urquan

# meson.build's sources, but for sdl2_pure.c, SDL's renderer, which
# video.c takes the place of; SDL's threads, the game's POSIX ones used;
# and audiodrv_sdl.c, SDL's sound, audiodrv_gus.c's GUS in its place
GAME_SRCS := $(filter-out src/libs/graphics/sdl/sdl2_pure.c \
	src/libs/threads/sdl/sdlthreads.c \
	src/libs/sound/mixer/sdl/audiodrv_sdl.c, \
	$(shell sed -n "/^sources = \[/,/^\]/s/.*'\(src\/[^']*\)'.*/\1/p" meson.build))
PORT_SRCS := surface video audiodrv_gus

# meson.build's defines, with the game's POSIX threads for SDL's, and the
# GUS's music (SKINKMAX_GUS); libskinkmax-sdl's SDL 2, with skinkmax/'s
# surfaces
PKG_CONFIG ?= pkg-config
GAME_CPPFLAGS := -I$(PORT) $(shell $(PKG_CONFIG) --cflags skinkmax-sdl2) \
	-I$(BUILD) -Isrc -Isrc/libs \
	-DGFXMODULE_SDL -DHAVE_JOYSTICK -DHAVE_ZIP=1 -DTHREADLIB_PTHREAD \
	-DNETPLAY=FULL -DSKINKMAX_GUS
LDLIBS += -lmikmod -lgus $(shell $(PKG_CONFIG) --libs skinkmax-sdl2) -lpng \
	-lvorbisfile -lz -lpthread -lm

OBJS := $(patsubst src/%.c,$(BUILD)/game/%.o,$(GAME_SRCS)) \
	$(addprefix $(BUILD)/port/,$(addsuffix .o,$(PORT_SRCS)))

all: $(BUILD)/urquan

$(BUILD)/urquan: $(OBJS)
	$(CC) $(CFLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

# meson.build's configure_file, with its checks' answers for musl
$(BUILD)/config_unix.h: src/config_unix.h.in
	@mkdir -p $(dir $@)
	sed -e 's|@CONTENTDIR@|$(CONTENTDIR)|' \
		-e 's|@WORDS_BIGENDIAN@|#undef WORDS_BIGENDIAN|' \
		-e 's|@HAVE_STRUPR@|#undef HAVE_STRUPR|' \
		-e 's|@HAVE_STRICMP@|#undef HAVE_STRICMP|' \
		-e 's|@\(HAVE_[A-Z_]*\)@|#define \1|' $< > $@

$(OBJS): $(BUILD)/config_unix.h

$(BUILD)/game/%.o: src/%.c
	@mkdir -p $(dir $@)
	$(CC) $(GAME_CPPFLAGS) $(CFLAGS) -c $< -o $@

$(BUILD)/port/%.o: $(PORT)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(GAME_CPPFLAGS) $(CFLAGS) -Wall -c $< -o $@

clean:
	rm -rf $(BUILD)

.PHONY: all clean
