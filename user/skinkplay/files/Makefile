# skinkplay: Skink Max's music player

PKGS = adplug libcurl libmikmod libopenmpt ncursesw zlib
PKG_CONFIG ?= pkg-config

CPPFLAGS += $(shell $(PKG_CONFIG) --cflags $(PKGS))
LIBS = $(shell $(PKG_CONFIG) --libs $(PKGS)) -lopl3 -lskinkmax -lpthread

OBJS = main.o library.o gus.o opl.o info.o modland.o

all: skinkplay

%.o: %.c skinkplay.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

%.o: %.cpp skinkplay.h
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c -o $@ $<

skinkplay: $(OBJS)
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ $(OBJS) $(LIBS)

clean:
	rm -f skinkplay $(OBJS)
