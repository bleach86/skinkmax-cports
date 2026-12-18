# Second Reality++ on Skink Max: the demo with skinkmax/'s picture and
# music (graphics.cpp, audio.cpp, on libskinkmax and libgus) in place of
# Graphics/Graphics.cpp's window and OpenGL and Music/audioPlayer.cpp's
# SDL. Built from the source's top: make -f skinkmax/Makefile

CXX ?= c++
CXXFLAGS ?= -O2

OUT := build-skinkmax

CXX_SOURCES := main.cpp $(wildcard Blob/*.cpp Graphics/*.cpp Music/*.cpp Parts/*.cpp Parts/*/*.cpp skinkmax/*.cpp)
CXX_SOURCES := $(filter-out Graphics/Graphics.cpp Music/audioPlayer.cpp,$(CXX_SOURCES))
OBJECTS := $(CXX_SOURCES:%.cpp=$(OUT)/%.o)

all: $(OUT)/secondreality

$(OUT)/secondreality: $(OBJECTS)
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ $^ -lgus -lskinkmax -pthread

$(OUT)/%.o: %.cpp
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -std=c++20 -pthread -I. -c -o $@ $<

clean:
	rm -rf $(OUT)

.PHONY: all clean
