# libopl3: Skink Max's OPL3 through /dev/opl3, as a shared library

all: libopl3.so.1

opl3.o: opl3.c libopl3.h
	$(CC) $(CFLAGS) -fPIC -c -o $@ opl3.c

libopl3.so.1: opl3.o
	$(CC) $(CFLAGS) $(LDFLAGS) -shared -Wl,-soname,libopl3.so.1 -o $@ opl3.o -lpthread
