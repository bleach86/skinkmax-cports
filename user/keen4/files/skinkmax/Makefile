# Omnispeak for Skink Max, one episode (EPISODE=4, 5 or 6, Keen 4
# by default), in place of CMake and SDL: the game's sources, as C, with the
# default options, less the OPL emulators; the Skink Max backends
# (src/id_vl_skinkmax.c, id_in_skinkmax.c, id_sd_skinkmax.c), on
# libskinkmax, with libopl3 for the OPL3 and libgus for the GUS. Run from
# the tree's top:
#   make -f skinkmax/Makefile EPISODE=5 CC="..." CFLAGS="..." LDFLAGS="..."

CC      ?= cc
CFLAGS  ?= -O2
LDFLAGS ?=

EPISODE ?= 4
GAME := keen$(EPISODE)

BUILD := build-skinkmax

KEENPATH := /usr/share/games/$(GAME)
OMNIPATH := /usr/share/omnispeak/$(GAME)

DEFS := -DWITH_KEEN$(EPISODE) -DSKINKMAX \
	-DSKINKMAX_GAME='"$(GAME)"' -DSKINKMAX_EXT='"CK$(EPISODE)"' \
	-DFS_DEFAULT_KEEN_PATH='"$(KEENPATH)"' \
	-DFS_DEFAULT_OMNI_PATH='"$(OMNIPATH)"'
CPPFLAGS := -I. -Isrc $(DEFS)
# -std=gnu99, as upstream's Makefile has it: opendir() and friends
STD := -std=gnu99
WARN := -Wall
LDLIBS += -lskinkmax -lopl3 -lgus -lpthread -lm

ID := id_ca id_cfg id_fs id_in id_mm id_rf id_sd id_str id_ti id_us_1 \
	id_us_2 id_us_textscreen id_vh id_vl
EP := $(addprefix ck$(EPISODE)_,map misc obj1 obj2 obj3)
# (ck_us_2.c is id_us_2.c's, included)
CK := ck_act ck_cross ck_game ck_inter ck_keen ck_main ck_map ck_misc \
	ck_obj ck_phys ck_play ck_quit ck_text icon
BACKENDS := id_in_skinkmax id_sd_skinkmax id_vl_skinkmax
OBJS := $(addprefix $(BUILD)/src/,$(addsuffix .o,$(ID) $(EP) $(CK) $(BACKENDS)))

$(BUILD)/omnispeak: $(OBJS)
	$(CC) $(CFLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(BUILD)/src/%.o: src/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(STD) $(WARN) $(CFLAGS) -c $< -o $@

clean:
	rm -rf $(BUILD)

.PHONY: clean
