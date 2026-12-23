# gusmidi: General MIDI on Skink Max's GUS, an ALSA sequencer port, on
# libgusmidi; and gusmidi-patches

all: gusmidi gusmidi-patches

gusmidi: gusmidi.c
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ gusmidi.c -lgusmidi -lgus -lasound -lpthread

# blast, from zlib's contrib (the package's source)
gusmidi-patches: gusmidi-patches.c contrib/blast/blast.c contrib/blast/blast.h
	$(CC) $(CFLAGS) $(LDFLAGS) -Icontrib/blast -o $@ gusmidi-patches.c contrib/blast/blast.c -lminizip -lz
