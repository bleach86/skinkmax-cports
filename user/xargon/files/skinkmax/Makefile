# Xargon for Skink Max, in place of autotools, SDL and the OPL emulator:
# the port's sources as src/Makefile.am lists them, less the emulator
# (dbopl.cpp), with the Skink Max layer (skinkmax/: the keyboard and pad,
# and WORX's calls on the OPL3, through AdPlug, and the GUS, through
# libgus), on libskinkmax. One program an episode. Run from the tree's top:
#   make -f skinkmax/Makefile CC="..." CXX="..." CFLAGS="..." CXXFLAGS="..." LDFLAGS="..."

CC         ?= cc
CXX        ?= c++
CFLAGS     ?= -O2
CXXFLAGS   ?= -O2
LDFLAGS    ?=
PKG_CONFIG ?= pkg-config
ADPLUG_CFLAGS ?= $(shell $(PKG_CONFIG) --cflags adplug)
ADPLUG_LIBS   ?= $(shell $(PKG_CONFIG) --libs adplug)

BUILD := build-skinkmax

CPPFLAGS := -DSKINKMAX_GAME='"xargon"'

# The game is Borland C, in files the port named .cpp (and compiled as
# C++ with GCC's -fpermissive): compiled as C here. Borland's char is
# signed, RISC-V's not; implicit int and empty returns as Borland took
# them; implicit declarations an error, as a pointer returned through
# one would lose its top half
GAMEFLAGS := -x c -std=gnu11 -fsigned-char -Wno-implicit-int \
	-Wno-return-mismatch -Werror=implicit-function-declaration
LDLIBS += $(ADPLUG_LIBS) -lskinkmax -lgus -lpthread

GAME := _xargon config gamectrl graphics music shapeman windows x_editor \
	x_info x_objman x_obj x_obj2 x_obj3 x_player port
PORT_C := keyboard
PORT_CXX := worx

OBJS := $(addprefix $(BUILD)/src/,$(addsuffix .o,$(GAME))) \
	$(addprefix $(BUILD)/skinkmax/,$(addsuffix .o,$(PORT_C) $(PORT_CXX)))

all: $(BUILD)/xargon1 $(BUILD)/xargon2 $(BUILD)/xargon3

$(BUILD)/xargon%: $(OBJS) $(BUILD)/src/x_vol%.o
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(BUILD)/src/%.o: src/%.cpp
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(GAMEFLAGS) $(CFLAGS) -c $< -o $@

$(BUILD)/skinkmax/%.o: skinkmax/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CPPFLAGS) $(ADPLUG_CFLAGS) $(CXXFLAGS) -c $< -o $@

$(BUILD)/skinkmax/%.o: skinkmax/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) -std=gnu11 -fsigned-char $(CFLAGS) -c $< -o $@

clean:
	rm -rf $(BUILD)

.PHONY: all clean
.SECONDARY:
