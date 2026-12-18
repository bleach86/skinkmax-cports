# xu4 for Skink Max: the game with src/screen_skinkmax.cpp,
# src/gpu_skinkmax.cpp and src/sound_skinkmax.cpp in place of GLV, OpenGL
# and Faun, on libskinkmax; jfaudiolib, the shared library, for the
# sound; Boron's library, configured as xu4's own builds configure it (its configure's
# --no-execute --no-socket --static --thread). Run from the tree's top:
#   make -f skinkmax/Makefile CC="..." CXX="..." LDFLAGS="..."

CC       ?= cc
CXX      ?= c++
CFLAGS   ?= -O2
CXXFLAGS ?= -O2
LDFLAGS  ?=
PKG_CONFIG ?= pkg-config

VERSION := 1.4.3
BUILD   := build-skinkmax
BORON   := boron

CPPFLAGS += -Isrc -Isrc/support -I$(BORON)/include \
	$(shell $(PKG_CONFIG) --cflags jfaudiolib) -DUSE_BORON -DCONF_MODULE -DNDEBUG \
	-DVERSION=\"$(VERSION)\" -DSKINKMAX
LDLIBS += -lpng -lz $(shell $(PKG_CONFIG) --libs jfaudiolib) -lskinkmax \
	-lpthread -lm
BORON_CPPFLAGS := -I$(BORON)/include -I$(BORON)/urlan -I$(BORON)/eval \
	-I$(BORON)/support -DCONFIG_CHECKSUM -DCONFIG_COMPRESS=1 -DCONFIG_HASHMAP \
	-DCONFIG_RANDOM -DCONFIG_LINENOISE -DCONFIG_STATIC -DCONFIG_THREAD

CSRCS := lzw/hash lzw/lzw support/notify support/stringTable \
	support/txf_draw support/unzip module support/cdi
CXXSRCS := annotation aura camp cheat city codex combat controller context \
	creature death debug direction discourse dungeon dungeonview error \
	event filesystem game gamebrowser gui image imageloader imagemgr \
	imageview intro item location map maploader menu menuitem names \
	object party person portal progress_bar rle savegame scale screen \
	settings shrine spell stats textview tile tileanim tileset tileview \
	u4file view xu4 lzw/u4decode lzw/u6decode config_boron \
	screen_skinkmax gpu_skinkmax sound_skinkmax
BORON_SRCS := urlan/env urlan/array urlan/binary urlan/block urlan/coord \
	urlan/date urlan/path urlan/string urlan/context urlan/gc \
	urlan/serialize urlan/tokenize urlan/vector urlan/parse_block \
	urlan/parse_string urlan/hashmap support/str support/mem_util \
	support/quickSortIndex support/fpconv support/well512 unix/os \
	eval/boron eval/port_file eval/wait eval/random eval/port_thread

OBJS := $(addprefix $(BUILD)/,$(addsuffix .o,$(CSRCS) $(CXXSRCS))) \
	$(addprefix $(BUILD)/boron/,$(addsuffix .o,$(BORON_SRCS)))

$(BUILD)/xu4: $(OBJS)
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(BUILD)/%.o: src/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

$(BUILD)/%.o: src/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

$(BUILD)/boron/%.o: $(BORON)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(BORON_CPPFLAGS) $(CFLAGS) -std=gnu99 -c $< -o $@
