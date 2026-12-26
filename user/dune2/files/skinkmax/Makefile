# OpenDUNE for Skink Max, in place of configure and SDL: the game's
# sources as source.list lists them for Linux, less its video and audio
# backends and the scalers; the Skink Max backend (src/video/
# video_skinkmax.c for the screen, keyboard and mouse, src/audio/
# gus_skinkmax.c for the speech and effects and the MIDI music, src/audio/
# adlib.c and adlplay.cpp for the AdLib's music and effects), on
# libskinkmax, libgus, libgusmidi, AdPlug and libopl3.
# Run from the tree's top:
#   make -f skinkmax/Makefile CC="..." CXX="..." CFLAGS="..." CXXFLAGS="..."

CC       ?= cc
CXX      ?= c++
PKG_CONFIG ?= pkg-config
CFLAGS   ?= -O2
CXXFLAGS ?= -O2
LDFLAGS  ?=

BUILD := build-skinkmax

VERSION := 0.9

# src/os/strings.h declares snprintf as glibc does, with glibc's __THROW,
# which musl hasn't
CPPFLAGS := -Iinclude -DUNIX -DNDEBUG -DSKINKMAX -DDUNE_DATA_DIR='""' \
	-D__THROW=
STD := -std=gnu99
WARN := -Wall
# AdPlug's headers want libbinio's folder, as their pkg-config has it
ADPLUG_CFLAGS := $(shell $(PKG_CONFIG) --cflags adplug)
LDLIBS += -lskinkmax -lgusmidi -lgus -ladplug -lbinio -lopl3 -lpthread -lm

SRCS := animation audio/driver audio/mt32mpu audio/sound codec/format40 \
	codec/format80 config crashlog/crashlog crashlog/crashlog_none \
	cutscene explosion file gfx gui/editbox gui/font gui/gui gui/mentat \
	gui/security gui/viewport gui/widget gui/widget_click \
	gui/widget_draw house ini inifile input/input input/mouse load map \
	object opendune os/endian os/error os/readdir pool/house \
	pool/structure pool/team pool/unit save saveload/house saveload/info \
	saveload/map saveload/object saveload/saveload saveload/scenario \
	saveload/scriptengine saveload/structure saveload/team saveload/unit \
	scenario script/general script/script script/structure script/team \
	script/unit sprites string structure table/actioninfo \
	table/animation table/explosion table/houseanimation \
	table/houseinfo table/landscapeinfo table/movementtype \
	table/selectiontype table/sound table/structureinfo \
	table/teamaction table/tilediff table/unitinfo table/widget \
	table/widgetinfo table/windowdesc team tile timer tools unit wsa \
	video/video_skinkmax audio/gus_skinkmax audio/adlib
CXXSRCS := audio/adlplay

OBJS := $(addprefix $(BUILD)/src/,$(addsuffix .o,$(SRCS) $(CXXSRCS))) \
	$(BUILD)/rev.o

# linked as C++, for AdPlug
$(BUILD)/dune2: $(OBJS)
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

# the revision, as configure writes it
$(BUILD)/rev.c: src/rev.c.in
	@mkdir -p $(dir $@)
	sed -e 's/!!VERSION!!/$(VERSION)/' -e 's/!!MODIFIED!!/0/' $< > $@

# its headers from src/, without src/string.h over <string.h>
$(BUILD)/rev.o: $(BUILD)/rev.c
	$(CC) $(CPPFLAGS) -iquote src $(STD) $(WARN) $(CFLAGS) -c $< -o $@

$(BUILD)/src/%.o: src/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(STD) $(WARN) $(CFLAGS) -c $< -o $@

# without OpenDUNE's headers: its bool is C's
$(BUILD)/src/%.o: src/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(ADPLUG_CFLAGS) $(WARN) $(CXXFLAGS) -c $< -o $@

clean:
	rm -rf $(BUILD)

.PHONY: clean
