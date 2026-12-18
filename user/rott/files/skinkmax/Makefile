# Rise of the Triad (Taradino) for Skink Max: the game, jfaudiolib (the
# shared library) for its sound and music, and skinkmax/ in place of SDL.
# Run from the tree's top:
#   make -f skinkmax/Makefile CC="..." CFLAGS="..." LDFLAGS="..."

CC      ?= cc
CFLAGS  ?= -O3 -flto
LDFLAGS ?=
PKG_CONFIG ?= pkg-config

GAME  := rott
PORT  := skinkmax
BUILD := build-skinkmax

VERSION := 2026.11.29

# The game's own FX_ and MUSIC_ renamed ROTT_..., under jfaudiolib's
GAME_CPPFLAGS := -I$(GAME) -I$(PORT) -include $(PORT)/rottrename.h \
	-DPACKAGE_STRING='"Taradino $(VERSION)"' -DPACKAGE_TARNAME='"taradino"' \
	-DHAVE_DIRENT_H
# The glue sees the game's headers first, then jfaudiolib's sndcards.h
PORT_CPPFLAGS := $(GAME_CPPFLAGS) $(shell $(PKG_CONFIG) --cflags jfaudiolib)
UPSTREAM_CFLAGS := -std=gnu99 -fno-strict-aliasing -w
LDLIBS += $(shell $(PKG_CONFIG) --libs jfaudiolib) -lskinkmax -lpthread -lm

# SDL's parts of the game, replaced by skinkmax/
NOT_GAME := modexlib fx_mixer sdlmusic adlmusic dukemusc vgatext
GAME_SRCS := $(filter-out $(NOT_GAME),$(basename $(notdir $(wildcard $(GAME)/*.c))))
PORT_SRCS := modexlib fx_skinkmax music_skinkmax

OBJS := $(addprefix $(BUILD)/game/,$(addsuffix .o,$(GAME_SRCS))) \
	$(addprefix $(BUILD)/port/,$(addsuffix .o,$(PORT_SRCS)))

$(BUILD)/rott: $(OBJS)
	$(CC) $(CFLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(BUILD)/game/%.o: $(GAME)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(GAME_CPPFLAGS) $(CFLAGS) $(UPSTREAM_CFLAGS) -c $< -o $@

$(BUILD)/port/%.o: $(PORT)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(PORT_CPPFLAGS) $(CFLAGS) -std=gnu99 -Wall -c $< -o $@

clean:
	rm -rf $(BUILD)

.PHONY: clean
