/*
 * libopl3: Skink Max's OPL3, the YMF262 in its core, for programs that
 * write the chip's ports, as DOS programs wrote an AdLib's or a Sound
 * Blaster's. /dev/opl3 is the chip's page: its four ports are the page's
 * first four bytes, as an ISA card has them at 0x388:
 *
 *   0  bank 0's address; reads give the status
 *   1  bank 0's data
 *   2  bank 1's address
 *   3  bank 1's data
 *
 * The core takes the ports' accesses far faster than a card's bus did,
 * and the chip, like the real one, misses a key off and the key on after
 * it closer together than a sample: so each access here takes at least
 * the time one took on a card, the shortest ISA bus cycle (2 clocks at
 * 8.33 MHz, OPL3_ACCESS_NS), and a program's delays, reads of the status
 * port after each write, last as long as they did there.
 *
 * One program at a time has the chip: another's opl3_open fails with
 * EBUSY. When the program closes it, or exits, the kernel resets the chip.
 *
 * Copyright (C) 2026 Skink Max. MIT licence: see
 * /usr/share/licenses/libopl3/LICENSE.
 */

#ifndef LIBOPL3_H
#define LIBOPL3_H

#ifdef __cplusplus
extern "C" {
#endif

/* An access's time on a card's bus, in ns */
#define OPL3_ACCESS_NS 240

/* Maps /dev/opl3: 0, or -1 with errno set. 0 if it's open already */
int opl3_open(void);
/* Unmaps it; the kernel resets the chip */
void opl3_close(void);
/* Whether it's open */
int opl3_is_open(void);

/* Port 0 to 3, read or written, an access's time; not open, reads give
   0xff and writes do nothing */
unsigned opl3_in(unsigned port);
void opl3_out(unsigned port, unsigned value);
/* That many accesses' time: a delay loop's reads of a port */
void opl3_wait(unsigned accesses);

/* Register reg, 0x000 to 0x0ff in bank 0 and 0x100 to 0x1ff in bank 1:
   its address, addr_wait accesses' time, its value, data_wait accesses'
   time, under the lock. The waits are the reads of the status port the
   program made after each, past the write's own access: id's games read 6
   and 35 times; an AdLib's documentation has 3.3 us and 23 us from each
   write, 13 and 95 */
void opl3_write(unsigned reg, unsigned value, unsigned addr_wait,
		unsigned data_wait);

/* The lock opl3_write takes, for a program writing from more than one
   thread a register at a time with opl3_out; it can be taken again by
   the thread holding it */
void opl3_lock(void);
void opl3_unlock(void);

#ifdef __cplusplus
}
#endif

#endif
