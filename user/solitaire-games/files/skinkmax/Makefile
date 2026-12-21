# The card games for Skink Max: upstream's sdl/ front end, with
# skinkmax/'s screen and sound in place of its video.cpp and sound.cpp and
# libskinkmax-sdl's SDL 3. Run from the tree's top:
#   make -f skinkmax/Makefile CXX="..." CXXFLAGS="..." LDFLAGS="..."

CXX      ?= c++
CXXFLAGS ?= -O2
LDFLAGS  ?=
HOSTCXX  ?= c++

BUILD := build-skinkmax
DATADIR ?= /usr/share/games/solitaire-games/

PKG_CONFIG ?= pkg-config
CPPFLAGS := -Iskinkmax $(shell $(PKG_CONFIG) --cflags skinkmax-sdl3) \
	-DSOLITAIRE_DATADIR='"$(DATADIR)"'
LDLIBS += $(shell $(PKG_CONFIG) --libs skinkmax-sdl3) -lm

GAMES  := klondike freecell spider pyramid
COMMON := $(addprefix $(BUILD)/sdl/,app.o gfx.o cards.o ui.o zipfile.o \
	stb_impl.o) $(addprefix $(BUILD)/skinkmax/,video.o sound.o)

# the cards' widths at 640x480: Klondike's with one, two and three decks,
# FreeCell's and its double game's, Spider's, Pyramid's
WIDTHS := 55 56 61 71 73 81

all: $(addprefix $(BUILD)/,$(GAMES)) $(BUILD)/data/cards.zip \
	$(BUILD)/data/sound.zip

# Both stored, not compressed, which takes seconds to undo at each start.
# The deck, but for its back (the program draws one), and its pictures at
# those widths
$(BUILD)/data/cards.zip: cards/cards.zip $(BUILD)/mkcards
	rm -rf $@ $(BUILD)/cards
	mkdir -p $(dir $@) $(BUILD)/cards
	unzip -q $< -x back.png '*_joker.png' -d $(BUILD)/cards
	zip -q -0 -X -j $@ $(BUILD)/cards/*.png
	$(BUILD)/mkcards $@ $(dir $@) $(WIDTHS)

$(BUILD)/data/sound.zip: sound/sound.zip
	rm -rf $@ $(BUILD)/sound
	mkdir -p $(dir $@) $(BUILD)/sound
	unzip -q $< -x test.wav -d $(BUILD)/sound
	zip -q -0 -X -j $@ $(BUILD)/sound/*.wav

$(BUILD)/mkcards: skinkmax/mkcards.cpp sdl/cards.cpp sdl/gfx.cpp \
		sdl/zipfile.cpp sdl/stb_impl.cpp
	@mkdir -p $(dir $@)
	$(HOSTCXX) -std=c++17 -O2 -w $^ -o $@

$(BUILD)/%: $(BUILD)/sdl/%.o $(COMMON)
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(BUILD)/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) -std=c++17 $(CPPFLAGS) -Wall -Wextra $(CXXFLAGS) -c $< -o $@

$(BUILD)/sdl/stb_impl.o: CXXFLAGS += -w

clean:
	rm -rf $(BUILD)

.PHONY: all clean
.DELETE_ON_ERROR:
.SECONDARY:
