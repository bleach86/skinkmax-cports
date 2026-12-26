# OpenTitus for Skink Max, in place of Makefile_linux: the game's sources
# as it lists them, on SDL 1.2's calls from libskinkmax-sdl, with the
# Skink Max files (skinkmax/: the OPL library's calls on libopl3's OPL3,
# in place of upstream's prebuilt one, and the game's folder and music)
# Run from the tree's top:
#   make -f skinkmax/Makefile CC="..." CFLAGS="..."

CC       ?= cc
PKG_CONFIG ?= pkg-config
CFLAGS   ?= -O2
LDFLAGS  ?=

BUILD := build-skinkmax

CPPFLAGS := -Iinclude -Iopl -Iskinkmax -DSKINKMAX \
	$(shell $(PKG_CONFIG) --cflags skinkmax-sdl12)
# the game's C is C89's: functions without a type are ints, and some
# return nothing, as gcc let them in 2012; its headers define its
# globals, made one as they were then
STD := -std=gnu89 -Wno-error=return-mismatch -fcommon
LDLIBS += $(shell $(PKG_CONFIG) --libs skinkmax-sdl12) -lopl3 -lpthread -lm

SRCS := opentitus src/audio src/common src/draw src/enemies src/engine \
	src/elevators src/fonts src/gates src/keyboard src/level src/menu \
	src/objects src/original src/player src/reset src/scroll src/settings \
	src/sprites src/sqz src/tile_animation src/viewimage \
	skinkmax/opl_skinkmax skinkmax/skinkmax

OBJS := $(addprefix $(BUILD)/,$(addsuffix .o,$(SRCS)))

$(BUILD)/titus: $(OBJS)
	$(CC) $(CFLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(BUILD)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(STD) $(CFLAGS) -c $< -o $@

clean:
	rm -rf $(BUILD)

.PHONY: clean
