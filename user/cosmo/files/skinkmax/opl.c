/*
 * Cosmo-Engine on Skink Max: the core's OPL3, through libopl3. A register
 * is written as the game wrote it (SetAdLibRegister, Cosmore's game2.c,
 * which is id's alOut): the address port, 6 reads of the status port, the
 * data port, 35 reads, each access an ISA bus cycle's time, as on a card.
 * The chip is left in OPL2 mode, the AdLib's, which the game's music was
 * written for. libopl3's lock keeps the sound's thread's writes and the
 * game's apart; the kernel resets the chip as it's closed, or as the game
 * exits.
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 */

#include <errno.h>
#include <stdio.h>
#include <string.h>

#include <libopl3.h>

#include "opl.h"

static void write_bank(int bank, int reg, int val)
{
	opl3_write(bank << 8 | reg, val, 6, 35);
}

void SM_OplWrite(int reg, int val)
{
	write_bank(0, reg & 0xff, val);
}

int SM_OplOpen(void)
{
	int reg;

	if (opl3_is_open())
		return 0;
	if (opl3_open() < 0)
	{
		fprintf(stderr, SKINKMAX_GAME ": /dev/opl3: %s\n", strerror(errno));
		return -1;
	}

	/* The second bank silenced and zeroed, in OPL3 mode, where it's
	   reached; then OPL2 mode; then as the game's DetectAdLib leaves the
	   chip (Cosmore's game2.c): 0x01 to 0xf5 zeroed, then waveform select
	   on (0x01 0x20) and 0x08 0 */
	write_bank(1, 0x05, 0x01);
	for (reg = 0xb0; reg <= 0xb8; reg++)
		write_bank(1, reg, 0);
	for (reg = 0x20; reg <= 0xf5; reg++)
		write_bank(1, reg, 0);
	write_bank(1, 0x05, 0x00);
	for (reg = 0x01; reg <= 0xf5; reg++)
		write_bank(0, reg, 0);
	write_bank(0, 0x01, 0x20);
	write_bank(0, 0x08, 0x00);
	return 0;
}

void SM_OplClose(void)
{
	opl3_close();
}
