# OpenTyrian for Skink Max: the game, with skinkmax/ in place of SDL and
# of src/'s video, scalers and emulated OPL. Run from the tree's top:
#   make -f skinkmax/Makefile CC="..." CFLAGS="..." LDFLAGS="..."

CC      ?= cc
CFLAGS  ?= -O2
LDFLAGS ?=

GAME  := src
PORT  := skinkmax
BUILD := build-skinkmax

VERSION := v2.1.20260913
TYRIAN_DIR ?= /usr/share/games/tyrian

# libskinkmax-sdl's SDL 2 in place of SDL's, with skinkmax/'s surfaces
PKG_CONFIG ?= pkg-config
CPPFLAGS := -I$(PORT) $(shell $(PKG_CONFIG) --cflags skinkmax-sdl2) -I$(GAME) \
	-DNDEBUG -DTARGET_UNIX -DSKINKMAX_OPL3 \
	-DTYRIAN_DIR='"$(TYRIAN_DIR)"' -DOPENTYRIAN_VERSION='"$(VERSION)"'
LDLIBS += $(shell $(PKG_CONFIG) --libs skinkmax-sdl2) -lopl3 -lpthread -lm

# src/'s parts replaced by skinkmax/'s. network.c is built without the
# network game, which needs SDL_net.
NOT_GAME := video video_scale video_scale_hqNx opl
GAME_SRCS := $(filter-out $(NOT_GAME),$(basename $(notdir $(wildcard $(GAME)/*.c))))
PORT_SRCS := video video_scale opl

OBJS := $(addprefix $(BUILD)/game/,$(addsuffix .o,$(GAME_SRCS))) \
	$(addprefix $(BUILD)/port/,$(addsuffix .o,$(PORT_SRCS)))

$(BUILD)/opentyrian: $(OBJS)
	$(CC) $(CFLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(BUILD)/game/%.o: $(GAME)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) -std=iso9899:1999 -c $< -o $@

$(BUILD)/port/%.o: $(PORT)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) -std=gnu99 -Wall -c $< -o $@

clean:
	rm -rf $(BUILD)

.PHONY: clean
