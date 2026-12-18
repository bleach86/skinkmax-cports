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

# skinkmax/SDL.h in place of SDL's, found first
CPPFLAGS := -I$(PORT) -I$(GAME) -DNDEBUG -DTARGET_UNIX -DSKINKMAX_OPL3 \
	-DTYRIAN_DIR='"$(TYRIAN_DIR)"' -DOPENTYRIAN_VERSION='"$(VERSION)"'
LDLIBS += -lskinkmax -lopl3 -lpthread -lm

# src/'s parts replaced by skinkmax/'s. network.c is built without the
# network game, which needs SDL_net.
NOT_GAME := video video_scale video_scale_hqNx opl
GAME_SRCS := $(filter-out $(NOT_GAME),$(basename $(notdir $(wildcard $(GAME)/*.c))))
PORT_SRCS := sdl_skinkmax sdl_tables video video_scale opl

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
