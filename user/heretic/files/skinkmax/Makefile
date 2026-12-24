# Chocolate Doom, Heretic, Hexen or Strife for Skink Max (GAME=heretic,
# the default, GAME=doom, GAME=hexen or GAME=strife): the game with
# skinkmax/'s config.h, and src/'s Skink Max files (i_video_fbdev.c,
# i_input_tty.c, i_mouse_evdev.c, i_joystick_skinkmax.c and i_alsasound.c
# on libskinkmax, i_gussound.c on libgus, i_gusmusic.c on libgusmidi,
# i_stubs_skinkmax.c, opl/opl_skinkmax.c on libopl3, txt_skinkmax.c on
# libskinkmax-txt) in place of its SDL ones; and, for Doom, its setup
# program, chocolate-setup, as doom-setup (GAME-setup). Run from the
# tree's top:
#   make -f skinkmax/Makefile GAME=... CC="..." CFLAGS="..." LDFLAGS="..."

CC      ?= cc
CFLAGS  ?= -O2
LDFLAGS ?=

GAME ?= heretic
BUILD := build-skinkmax/$(GAME)

CPPFLAGS := -Iskinkmax -Isrc -Isrc/$(GAME) -Iopl -Itextscreen -DHAVE_CONFIG_H

# The text screens, textscreen's, on libskinkmax-txt (src/txt_skinkmax.c):
# Doom's ENDOOM, Heretic's and Strife's startup and exit screens. Hexen
# has none.
TXT_GAMES := doom heretic strife
TXT := $(filter $(GAME),$(TXT_GAMES))

# The setup program: Doom's, the one with an IWAD to pick
SETUP_GAMES := doom
SETUP := $(filter $(GAME),$(SETUP_GAMES))

LDLIBS += -lgusmidi -lgus -lopl3 $(if $(TXT),-lskinkmax-txt) -lskinkmax \
	-lpthread -lm

# src/'s, less SDL's: video, input, joystick, the SDL and PC speaker
# sound, FluidSynth and Windows music, and the network game's waiting
# screen (net_gui.c; the network game needs SDL2_net). i_musicpack.c and
# i_sdlmusic.c stay for what they have with SDL_mixer off: the music pack
# module that does nothing, and the Timidity config file.
COMMON := i_main i_system m_argv m_misc
BASE := aes_prng d_event d_iwad d_loop d_mode deh_str gusconf i_cdmus \
	i_glob i_musicpack i_oplmusic i_sdlmusic i_sound i_timer midifile \
	mus2mid m_bbox m_cheat \
	m_config m_controls m_fixed net_client net_common net_dedicated \
	net_io net_loop net_packet net_petname net_query net_sdl net_server \
	net_structrw sha1 memio tables v_diskicon v_video w_checksum w_main \
	w_wad w_file w_file_stdc w_file_posix w_merge z_zone
# Dehacked patches: Doom's, Heretic's and Strife's, not Hexen's
DEH := $(if $(filter doom heretic strife,$(GAME)),deh_io deh_main deh_mapping deh_text)
PORT := i_video_fbdev i_videohr_fbdev i_input_tty i_mouse_evdev i_gussound i_gusmusic \
	i_joystick_skinkmax i_gamepadconfig_skinkmax i_alsasound \
	i_stubs_skinkmax $(if $(TXT),i_endoom txt_skinkmax)
OPL := opl opl_queue opl_timer opl_skinkmax
# textscreen's: the writing, its colours and the cursor (txt_io.c)
TEXTSCREEN := $(if $(TXT),txt_io)
GAME_SRC := $(basename $(notdir $(wildcard src/$(GAME)/*.c)))

OBJS := $(addprefix $(BUILD)/src/,$(addsuffix .o,$(COMMON) $(BASE) $(DEH) $(PORT))) \
	$(addprefix $(BUILD)/opl/,$(addsuffix .o,$(OPL))) \
	$(addprefix $(BUILD)/textscreen/,$(addsuffix .o,$(TEXTSCREEN))) \
	$(addprefix $(BUILD)/game/,$(addsuffix .o,$(GAME_SRC)))

# chocolate-setup: src/setup/'s (setup_icon.c is no window's), and its
# files of src/ (src/Makefile.am's SETUP_FILES) and of the game's;
# textscreen's whole, on libskinkmax-txt (txt_skinkmax.c); its gamepad
# configurations the game's (i_gamepadconfig_skinkmax.c)
SETUP_SRC := $(filter-out setup_icon,$(basename $(notdir $(wildcard src/setup/*.c))))
SETUP_BASE := deh_str d_mode d_iwad i_timer m_config m_controls net_io \
	net_packet net_petname net_sdl net_query net_structrw z_native
SETUP_PORT := txt_skinkmax i_gamepadconfig_skinkmax
SETUP_TEXTSCREEN := $(filter-out txt_sdl,$(basename $(notdir $(wildcard textscreen/*.c))))
SETUP_OBJS := $(addprefix $(BUILD)/src/,$(addsuffix .o,$(COMMON) $(SETUP_BASE) $(SETUP_PORT))) \
	$(addprefix $(BUILD)/textscreen/,$(addsuffix .o,$(SETUP_TEXTSCREEN))) \
	$(addprefix $(BUILD)/setup/,$(addsuffix .o,$(SETUP_SRC)))
SETUP_LDLIBS := -lskinkmax-txt -lskinkmax -lm

all: $(BUILD)/$(GAME) $(if $(SETUP),$(BUILD)/$(GAME)-setup)

$(BUILD)/$(GAME): $(OBJS)
	$(CC) $(CFLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(BUILD)/$(GAME)-setup: $(SETUP_OBJS)
	$(CC) $(CFLAGS) $(LDFLAGS) $^ $(SETUP_LDLIBS) -o $@

$(BUILD)/src/%.o: src/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

$(BUILD)/setup/%.o: src/setup/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

$(BUILD)/textscreen/%.o: textscreen/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

$(BUILD)/opl/%.o: opl/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

$(BUILD)/game/%.o: src/$(GAME)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

clean:
	rm -rf $(BUILD)

.PHONY: all clean
