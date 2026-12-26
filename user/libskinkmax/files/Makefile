# libskinkmax: Skink Max's console, input, screen and sound, as a shared
# library

OBJS = sys.o fb.o pad.o audio.o mix.o timer.o

all: libskinkmax.so.1

%.o: %.c libskinkmax.h
	$(CC) $(CFLAGS) -fPIC -c -o $@ $<

libskinkmax.so.1: $(OBJS)
	$(CC) $(CFLAGS) $(LDFLAGS) -shared -Wl,-soname,libskinkmax.so.1 \
		-Wl,-Bsymbolic-functions -o $@ $(OBJS) -lasound -linput -lpthread
