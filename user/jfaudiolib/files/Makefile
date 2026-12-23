# jfaudiolib for Skink Max: the library as its games use it, with its
# ALSA (PCM and MIDI), OPL3 and GUS (effects and music) drivers, as a
# shared library

SRCS := drivers fx_man cd multivoc mix mixst pitch vorbis music midi \
	driver_nosound asssys driver_alsa driver_alsa_pcm driver_opl3 al_midi \
	gmtimbre fx_gus driver_gus miditimer
OBJS := $(addprefix src/,$(addsuffix .o,$(SRCS)))

all: libjfaudiolib.so.1

src/%.o: src/%.c
	$(CC) -Iinclude -Isrc -DHAVE_ALSA -DHAVE_ALSA_PCM -DHAVE_OPL3 -DHAVE_GUS $(CFLAGS) \
		-std=gnu99 -fno-strict-aliasing -fPIC -c $< -o $@

# Its calls of its own functions are to its own: a program may have
# functions of the same names (Rise of the Triad's FX_ and MUSIC_)
libjfaudiolib.so.1: $(OBJS)
	$(CC) $(CFLAGS) $(LDFLAGS) -shared -Wl,-soname,libjfaudiolib.so.1 \
		-Wl,-Bsymbolic-functions -o $@ $(OBJS) \
		-lopl3 -lgusmidi -lgus -lskinkmax -lasound -lpthread -lm
