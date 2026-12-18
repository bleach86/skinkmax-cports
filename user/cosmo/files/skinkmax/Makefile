# Cosmo-Engine for Skink Max, in place of CMake, SDL and SDL_mixer: the
# engine's sources as CMakeLists.txt lists them, less the OPL emulator
# (src/sound/opl.c), with libskinkmax-sdl's SDL 2 for the keyboard and
# pad, and the Skink Max backend (skinkmax/: the screen, the OPL3 and
# GUS), on libskinkmax, libopl3 and libgus. Run from the tree's top:
#   make -f skinkmax/Makefile CC="..." CFLAGS="..." LDFLAGS="..."

CC         ?= cc
CFLAGS     ?= -O2
LDFLAGS    ?=
PKG_CONFIG ?= pkg-config

BUILD := build-skinkmax

CPPFLAGS := -Isrc -I. -Iskinkmax $(shell $(PKG_CONFIG) --cflags skinkmax-sdl2) \
	-DSKINKMAX_GAME='"cosmo"'
# gnu11 for skinkmax/'s POSIX and Linux calls (upstream: C11)
STD := -std=gnu11
LDLIBS += $(shell $(PKG_CONFIG) --libs skinkmax-sdl2) -lopl3 -lgus -lpthread -lm

GAME := actor main player game palette util map input dialog tile \
	files/vol files/file video sound/music backdrop save status \
	actor_worktype effects actor_collision actor_toss font sound/sfx \
	sound/audio platforms fullscreen_image cartoon config high_scores \
	demo b800
PORT := opl sound

OBJS := $(addprefix $(BUILD)/src/,$(addsuffix .o,$(GAME))) \
	$(addprefix $(BUILD)/skinkmax/,$(addsuffix .o,$(PORT)))

$(BUILD)/cosmo: $(OBJS)
	$(CC) $(CFLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(BUILD)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(STD) $(CFLAGS) -c $< -o $@

clean:
	rm -rf $(BUILD)

.PHONY: clean
