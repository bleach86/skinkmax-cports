# gusmidi: General MIDI on Skink Max's GUS, an ALSA sequencer port

OBJ = gusmidi.o gus_wave.o gus_vol.o sequencer.o patchload.o

all: gusmidi gusmidi-patches

gusmidi.o: gusmidi.c gusmidi.h gmvoices.h
gus_vol.o: gus_vol.c gus_linearvol.h
gus_wave.o sequencer.o patchload.o: gusmidi.h

%.o: %.c
	$(CC) $(CFLAGS) -c -o $@ $<

gusmidi: $(OBJ)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $(OBJ) -lgus -lasound -lpthread

# blast, from zlib's contrib (the package's source)
gusmidi-patches: gusmidi-patches.c contrib/blast/blast.c contrib/blast/blast.h
	$(CC) $(CFLAGS) $(LDFLAGS) -Icontrib/blast -o $@ gusmidi-patches.c contrib/blast/blast.c -lminizip -lz
