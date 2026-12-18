# Cosmo-Engine for Skink Max, in place of CMake, SDL and SDL_mixer: the
# engine's sources as CMakeLists.txt lists them, less the OPL emulator
# (src/sound/opl.c), with the Skink Max backend (skinkmax/: the keyboard
# and pad as SDL's events, the OPL3 and GUS), on libskinkmax, libopl3 and
# libgus.
# SDL's headers are used for its types alone; no SDL
# library is linked. Run from the tree's top:
#   make -f skinkmax/Makefile CC="..." CFLAGS="..." LDFLAGS="..."

CC         ?= cc
CFLAGS     ?= -O2
LDFLAGS    ?=
PKG_CONFIG ?= pkg-config
SDL_CFLAGS ?= $(shell $(PKG_CONFIG) --cflags sdl2)

BUILD := build-skinkmax

CPPFLAGS := -Isrc -I. $(SDL_CFLAGS) -DSKINKMAX_GAME='"cosmo"'
# gnu11 for skinkmax/'s POSIX and Linux calls (upstream: C11)
STD := -std=gnu11
LDLIBS += -lskinkmax -lopl3 -lgus -lpthread -lm

GAME := actor main player game palette util map input dialog tile \
	files/vol files/file video sound/music backdrop save status \
	actor_worktype effects actor_collision actor_toss font sound/sfx \
	sound/audio platforms fullscreen_image cartoon config high_scores \
	demo b800
PORT := opl sound events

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
