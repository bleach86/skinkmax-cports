/*
 * Raptor on Skink Max: the core's OPL3, through libopl3, written as
 * Chocolate Doom's OPL_WriteRegister writes a real chip: the address
 * port, then the data port, each followed by reads of the status port as
 * the AdLib's waits (6 and 35), each access an ISA bus cycle's time, as on
 * a card. libopl3's lock keeps the music's thread's writes and the game's
 * apart; the kernel resets the chip as it's closed, or as the game exits.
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

void SM_OplWrite(int reg, int val)
{
	opl3_write(reg & 0x1ff, val, 6, 35);
}

int SM_OplOpen(void)
{
	int reg;

	if (opl3_is_open())
		return 0;
	if (opl3_open() < 0)
	{
		fprintf(stderr, "raptor: /dev/opl3: %s\n", strerror(errno));
		return -1;
	}

	/* OPL3 mode, to reach the second bank; then both banks zeroed, the
	   music's InitRegisters setting what it uses */
	SM_OplWrite(0x105, 0x01);
	SM_OplWrite(0x104, 0x00);
	for (reg = 0xb0; reg <= 0xb8; reg++)
	{
		SM_OplWrite(reg, 0);
		SM_OplWrite(0x100 | reg, 0);
	}
	for (reg = 0x20; reg <= 0xf5; reg++)
	{
		SM_OplWrite(reg, 0);
		SM_OplWrite(0x100 | reg, 0);
	}
	return 0;
}

void SM_OplClose(void)
{
	opl3_close();
}
