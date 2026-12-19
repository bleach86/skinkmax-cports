# libchipplay: music played by Skink Max's GUS and OPL3, as a shared
# library

PKGS = adplug libmikmod libopenmpt zlib
PKG_CONFIG ?= pkg-config

CPPFLAGS += $(shell $(PKG_CONFIG) --cflags $(PKGS))
LIBS = $(shell $(PKG_CONFIG) --libs $(PKGS)) -lopl3 -lskinkmax -lpthread

OBJS = chip.o kind.o text.o gus.o opl.o

all: libchipplay.so.1

%.o: %.c chipplay.h chipplay_int.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -fPIC -c -o $@ $<

%.o: %.cpp chipplay.h chipplay_int.h
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -fPIC -c -o $@ $<

libchipplay.so.1: $(OBJS) chipplay.map
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -shared -Wl,-soname,libchipplay.so.1 \
		-Wl,--version-script=chipplay.map -o $@ $(OBJS) $(LIBS)

clean:
	rm -f libchipplay.so.1 $(OBJS)
