# libskinkmax-txt: textscreen's screen, keys and mouse on libskinkmax;
# textscreen's font, code page and key names from Chocolate Doom's source,
# the tree this is built in

CHOCO = .

all: libskinkmax-txt.so.0

txt.o: txt.c skinkmax-txt.h
	$(CC) $(CFLAGS) -fPIC -I. -I$(CHOCO)/textscreen -I$(CHOCO)/src \
		-c -o $@ txt.c

libskinkmax-txt.so.0: txt.o
	$(CC) $(CFLAGS) $(LDFLAGS) -shared -Wl,-soname,$@ \
		-Wl,-Bsymbolic-functions -o $@ txt.o -lskinkmax
