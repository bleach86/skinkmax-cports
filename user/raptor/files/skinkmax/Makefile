# Raptor for Skink Max, in place of CMake and SDL: the game's sources as
# CMakeLists.txt lists them, with its setup (src/setup, BUILD_WITH_SETUP
# on) and textscreen, less SDL's video (src/i_video.cpp), the OPL
# emulator (src/opl3.cpp), the MIDI devices (src/mpu*.cpp) and
# textscreen's SDL (txt_sdl.c); the Skink Max backend
# (src/i_video_skinkmax.cpp), its OPL3 (skinkmax/opl.c), its GUS's music
# (src/mpugus.cpp) and its textscreen (src/txt_skinkmax.c), on
# libskinkmax, libskinkmax-txt, libopl3, libgus and libgusmidi.
# Run from the tree's top:
#   make -f skinkmax/Makefile CC="..." CXX="..." CFLAGS="..." CXXFLAGS="..."

CC       ?= cc
CXX      ?= c++
CFLAGS   ?= -O2
CXXFLAGS ?= -O2
LDFLAGS  ?=

BUILD := build-skinkmax

DATADIR := /usr/share/games/raptor

TXT := include/textscreen/include

# textscreen, for the setup, and its code page table, for the last screen
# (src/i_lastscr.cpp)
CPPFLAGS := -Isrc -I$(TXT) -DRAPTOR_DATADIR='"$(DATADIR)"' \
	-DBUILD_WITH_SETUP=1
# C++11, as CMakeLists.txt has it
CXXSTD := -std=gnu++11
STD := -std=gnu99
WARN := -Wall
LDLIBS += -lskinkmax-txt -lskinkmax -lopl3 -lgusmidi -lgus -lpthread -lm

GAME := tile gssapi objects tile_a windows flame i_lastscr joyapi kbdapi \
	glbapi musapi movie_a ptrapi_a swdapi imsapi store i_oplmusic bonus \
	anims shadow movie m_misc shots eshot gfxapi_a dspapi vmemapi rap demo \
	prefapi gfxapi intro help input fx ptrapi loadsave enemy
SETUP := se_input se_main se_music se_prefapi se_sound se_txt_joyinput \
	se_txt_keyinput se_txt_mouseinput
TEXTSCREEN := txt_button txt_checkbox txt_conditional txt_desktop \
	txt_dropdown txt_fileselect txt_gui txt_inputbox txt_io txt_label \
	txt_radiobutton txt_scrollpane txt_separator txt_spinctrl txt_strut \
	txt_table txt_utf8 txt_widget txt_window_action txt_window
BACKEND := i_video_skinkmax mpugus txt_skinkmax
PORT := opl

OBJS := $(addprefix $(BUILD)/src/,$(addsuffix .o,$(GAME) $(BACKEND))) \
	$(addprefix $(BUILD)/src/setup/,$(addsuffix .o,$(SETUP))) \
	$(addprefix $(BUILD)/$(TXT)/,$(addsuffix .o,$(TEXTSCREEN))) \
	$(addprefix $(BUILD)/skinkmax/,$(addsuffix .o,$(PORT)))

$(BUILD)/raptor: $(OBJS)
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(BUILD)/src/%.o: src/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CPPFLAGS) $(CXXSTD) $(CXXFLAGS) -c $< -o $@

$(BUILD)/src/%.o: src/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(STD) $(WARN) $(CFLAGS) -c $< -o $@

$(BUILD)/$(TXT)/%.o: $(TXT)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(STD) $(CFLAGS) -c $< -o $@

$(BUILD)/skinkmax/%.o: skinkmax/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(STD) $(WARN) $(CFLAGS) -c $< -o $@

clean:
	rm -rf $(BUILD)

.PHONY: clean
