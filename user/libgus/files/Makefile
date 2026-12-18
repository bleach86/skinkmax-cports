# libgus: MikMod's GUS library for DOS (drivers/dos/dosgus.c), on
# Skink Max's /dev/gus, as a shared library, with our direct voice
# calls (drivers/dos/gusvoice.c)

OBJ = drivers/dos/dosgus.o drivers/dos/gusvoice.o

all: libgus.so.1

drivers/dos/dosgus.o: drivers/dos/dosgus.c drivers/dos/dosgus.h drivers/dos/libgus.h
	$(CC) $(CFLAGS) -fPIC -c -o $@ drivers/dos/dosgus.c

drivers/dos/gusvoice.o: drivers/dos/gusvoice.c drivers/dos/gusvoice.h drivers/dos/dosgus.h drivers/dos/libgus.h
	$(CC) $(CFLAGS) -fPIC -c -o $@ drivers/dos/gusvoice.c

libgus.so.1: $(OBJ)
	$(CC) $(CFLAGS) $(LDFLAGS) -shared -Wl,-soname,libgus.so.1 -o $@ $(OBJ) -lpthread
