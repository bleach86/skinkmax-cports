# libgusmidi: General MIDI on Skink Max's GUS, as a shared library

OBJ = libgusmidi.o gus_wave.o gus_vol.o recordings.o sequencer.o patchload.o

all: libgusmidi.so.1

libgusmidi.o: libgusmidi.c libgusmidi.h synth.h gmvoices.h
gus_vol.o: gus_vol.c synth.h
gus_wave.o recordings.o sequencer.o patchload.o: synth.h

%.o: %.c
	$(CC) $(CFLAGS) -fPIC -c -o $@ $<

libgusmidi.so.1: $(OBJ) libgusmidi.map
	$(CC) $(CFLAGS) $(LDFLAGS) -shared -Wl,-soname,libgusmidi.so.1 \
		-Wl,--version-script,libgusmidi.map -o $@ $(OBJ) -lgus -lpthread -lm
