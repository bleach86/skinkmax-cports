# libskinkmax-sdl: SDL 1.2's calls with the video, SDL 2's and SDL 3's
# but the video, on libskinkmax, as three shared libraries over one core

CORE = core.o tables.o

all: libskinkmax-sdl12.so.0 libskinkmax-sdl2.so.0 libskinkmax-sdl3.so.0

core.o tables.o: core.h include/SDL_scancode.h
sdl2.o: core.h include/SDL.h include/SDL_keycode.h include/SDL_scancode.h
sdl3.o: core.h include/SDL3/SDL.h include/SDL_scancode.h
sdl12.o: core.h include12/SDL/SDL.h include12/SDL/SDL_video.h include/SDL_scancode.h

%.o: %.c
	$(CC) $(CFLAGS) -fPIC -c -o $@ $<

libskinkmax-sdl2.so.0: $(CORE) sdl2.o
	$(CC) $(CFLAGS) $(LDFLAGS) -shared -Wl,-soname,$@ \
		-Wl,-Bsymbolic-functions -o $@ $(CORE) sdl2.o -lskinkmax -lpthread

libskinkmax-sdl3.so.0: $(CORE) sdl3.o
	$(CC) $(CFLAGS) $(LDFLAGS) -shared -Wl,-soname,$@ \
		-Wl,-Bsymbolic-functions -o $@ $(CORE) sdl3.o -lskinkmax -lpthread

libskinkmax-sdl12.so.0: $(CORE) sdl12.o
	$(CC) $(CFLAGS) $(LDFLAGS) -shared -Wl,-soname,$@ \
		-Wl,-Bsymbolic-functions -o $@ $(CORE) sdl12.o -lskinkmax -lpthread
