# Intenseflow for Skink Max, in place of CMake and SDL 3: the game's
# sources with the default options (ARTSEXTERN, DEBUGKEYS, DEMOSEXTERN,
# PLAYDEMOLIKEORIGINAL), less the OPL emulator; libskinkmax-sdl's SDL 3,
# with skinkmax/'s surfaces and window (SDL3/SDL_video.h, video.c), on
# libskinkmax, and libopl3 for the OPL3 and libgus for the GUS. Run from
# the tree's top:
#   make -f skinkmax/Makefile CC="..." CXX="..." CFLAGS="..." CXXFLAGS="..." LDFLAGS="..."

CC       ?= cc
CXX      ?= c++
CFLAGS   ?= -O2
CXXFLAGS ?= -O2
LDFLAGS  ?=

VERSION := 2026.12.14
BUILD := build-skinkmax

DEFS := -DPROJECT_NAME='"Intenseflow"' -DPROJECT_VERSION='"$(VERSION)"' \
	-DPROJECT_STRING='"Intenseflow $(VERSION)"' \
	-DPROJECT_LOWERNAME='"intenseflow"' \
	-DARTSEXTERN -DDEBUGKEYS -DDEMOSEXTERN -DPLAYDEMOLIKEORIGINAL
PKG_CONFIG ?= pkg-config
CPPFLAGS := -Iskinkmax $(shell $(PKG_CONFIG) --cflags skinkmax-sdl3) -Isrc \
	$(DEFS)
WARN := -Wall -Wpointer-arith -Wreturn-type -Wwrite-strings -Wcast-align
LDLIBS += $(shell $(PKG_CONFIG) --libs skinkmax-sdl3) -lopl3 -lgus -lpthread -lm

GAME := datadir id_ca id_in id_pm id_sd id_us_1 id_vh id_vl layouts_gen \
	signon states wl_act1 wl_act2 wl_agent wl_debug wl_draw wl_game \
	wl_inter wl_main wl_menu wl_play wl_state wl_text
PORT := video

OBJS := $(addprefix $(BUILD)/src/,$(addsuffix .o,$(GAME))) \
	$(addprefix $(BUILD)/skinkmax/,$(addsuffix .o,$(PORT)))

$(BUILD)/intenseflow: $(OBJS)
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(BUILD)/src/%.o: src/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CPPFLAGS) $(WARN) $(CXXFLAGS) -c $< -o $@

$(BUILD)/skinkmax/%.o: skinkmax/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(WARN) $(CFLAGS) -c $< -o $@

clean:
	rm -rf $(BUILD)

.PHONY: clean
