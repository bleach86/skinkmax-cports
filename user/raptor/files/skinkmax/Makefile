# Raptor for Skink Max, in place of CMake and SDL: the game's sources as
# CMakeLists.txt lists them, less SDL's video (src/i_video.cpp), the OPL
# emulator (src/opl3.cpp), the MIDI devices (src/mpu*.cpp) and the setup
# program (src/setup, BUILD_WITH_SETUP off); the Skink Max backend
# (src/i_video_skinkmax.cpp), its OPL3 (skinkmax/opl.c) and its GUS's
# music (src/mpugus.cpp), on libskinkmax, libopl3, libgus and libgusmidi.
# Run from the tree's top:
#   make -f skinkmax/Makefile CC="..." CXX="..." CFLAGS="..." CXXFLAGS="..."

CC       ?= cc
CXX      ?= c++
CFLAGS   ?= -O2
CXXFLAGS ?= -O2
LDFLAGS  ?=

BUILD := build-skinkmax

DATADIR := /usr/share/games/raptor

# textscreen's code page table, for the last screen (src/i_lastscr.cpp)
CPPFLAGS := -Isrc -Iinclude/textscreen/include \
	-DRAPTOR_DATADIR='"$(DATADIR)"'
# C++11, as CMakeLists.txt has it
CXXSTD := -std=gnu++11
STD := -std=gnu99
WARN := -Wall
LDLIBS += -lskinkmax -lopl3 -lgusmidi -lgus -lpthread -lm

GAME := tile gssapi objects tile_a windows flame i_lastscr joyapi kbdapi \
	glbapi musapi movie_a ptrapi_a swdapi imsapi store i_oplmusic bonus \
	anims shadow movie m_misc shots eshot gfxapi_a dspapi vmemapi rap demo \
	prefapi gfxapi intro help input fx ptrapi loadsave enemy
BACKEND := i_video_skinkmax mpugus
PORT := opl

OBJS := $(addprefix $(BUILD)/src/,$(addsuffix .o,$(GAME) $(BACKEND))) \
	$(addprefix $(BUILD)/skinkmax/,$(addsuffix .o,$(PORT)))

$(BUILD)/raptor: $(OBJS)
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(BUILD)/src/%.o: src/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CPPFLAGS) $(CXXSTD) $(CXXFLAGS) -c $< -o $@

$(BUILD)/skinkmax/%.o: skinkmax/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(STD) $(WARN) $(CFLAGS) -c $< -o $@

clean:
	rm -rf $(BUILD)

.PHONY: clean
