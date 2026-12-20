/*
 * kew on Skink Max: what the GUS and the OPL3 are playing, recorded by the
 * Sound Blaster 16 they go through, for the spectrum. See chip_record.c.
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

#ifndef KEW_CHIP_RECORD_H
#define KEW_CHIP_RECORD_H

#include <stdbool.h>

/* Whether the card can record: not on older cores */
bool chip_record_available(void);
/* The samples recorded since the last read, both sides as one, up to max;
   opens the card for recording at rate if it isn't yet. -1 if it can't, or
   some were missed */
int chip_record_read(float *out, int max, int rate);
/* The card's recording closed. While it's open the card plays at the
   same rate only */
void chip_record_close(void);

#endif
