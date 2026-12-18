# Shadow Warrior (JFShadowWarrior) for Skink Max: the engine, the game and
# skinkmax/layer.c (Duke Nukem 3D's), on libskinkmax, in place of
# jfbuild's SDL layer. Run from the tree's top:
#   make -f skinkmax/Makefile CC="..." LDFLAGS="..."

CC      ?= cc
# -O3 with link-time optimisation, which inlines the engine's small
# helpers across files (Duke Nukem 3D's measure: 19.1 fps on Skink Max
# against -O2's 15.8)
CFLAGS  ?= -O3 -flto
LDFLAGS ?=

ENGINE := jfbuild
MACT   := jfmact
GAME   := src
BUILD  := build-skinkmax

PKG_CONFIG ?= pkg-config

CPPFLAGS += -I$(ENGINE)/include -I$(ENGINE)/src -I$(MACT) -I$(GAME)
# Software renderer only, no assembly; RENDERTYPESDL is the engine's
# generic Unix code, its SDL layer replaced by skinkmax/layer.c
CPPFLAGS += -DRENDERTYPESDL=1 -DSKINKMAX
# The game data shared by every player, as upstream's Makefile has it
# (DATADIR), where sw-shareware puts the shareware episode; each
# player's own, in ~/.jfsw, is searched first
CPPFLAGS += -DDATADIR=\"/usr/share/games/jfsw\"
# The sound: jfaudiolib, Skink Max's, with its ALSA, OPL3 and GUS drivers
CPPFLAGS += $(shell $(PKG_CONFIG) --cflags jfaudiolib)
UPSTREAM_CFLAGS := -std=gnu99 -fno-strict-aliasing -w
LDLIBS += $(shell $(PKG_CONFIG) --libs jfaudiolib) -lskinkmax -lpthread -lm
# Duke Nukem 3D's layer; its environment variables SW_FPS and SW_BENCH
PORT_CPPFLAGS := -DGAME_ENV=\"SW\"

ENGINE_SRCS := a-c asmprot baselayer cache1d compat crc32 defs engine kplib mmulti \
	osd pragmas scriptfile textfont talltextfont smalltextfont version
MACT_SRCS   := util_lib file_lib control keyboard mouse mathutil scriplib animlib
GAME_SRCS   := actor ai anim border break bunny cache cheats colormap config \
	console coolg coolie copysect demo draw eel game girlninj goro grpscan \
	hornet interp interpsh inv jplayer jsector jweapon lava light mclip menus \
	miscactr morph net ninja osdcmds osdfuncs panel player predict quake \
	ripper ripper2 rooms rotator rts save scrip2 sector serp setup skel skull \
	slidor sounds spike sprite sumo swconfig sync text track vator vis \
	wallmove warp weapon zilla zombie saveable version
PORT_SRCS   := layer

OBJS := $(addprefix $(BUILD)/engine/,$(addsuffix .o,$(ENGINE_SRCS))) \
	$(addprefix $(BUILD)/mact/,$(addsuffix .o,$(MACT_SRCS))) \
	$(addprefix $(BUILD)/game/,$(addsuffix .o,$(GAME_SRCS))) \
	$(addprefix $(BUILD)/port/,$(addsuffix .o,$(PORT_SRCS)))

$(BUILD)/sw: $(OBJS)
	$(CC) $(CFLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(BUILD)/engine/%.o: $(ENGINE)/src/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(UPSTREAM_CFLAGS) -c $< -o $@

$(BUILD)/mact/%.o: $(MACT)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(UPSTREAM_CFLAGS) -c $< -o $@

$(BUILD)/game/%.o: $(GAME)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(UPSTREAM_CFLAGS) -c $< -o $@

$(BUILD)/port/%.o: skinkmax/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(PORT_CPPFLAGS) $(CFLAGS) -std=gnu99 -Wall -c $< -o $@
