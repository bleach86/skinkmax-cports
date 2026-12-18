/*
 * The Ur-Quan Masters on Skink Max: the GUS, shared between the music
 * (MikMod's player on its GUS driver, drv_ultra, which opens the card)
 * and the game's sound effects (audiodrv_gus.c). The card plays 14
 * voices at 44.1 kHz: the music has the first eight, the effects the
 * rest. Instruments in the card's memory are numbered apart: the music's
 * by MikMod's sample handles, below 256, the effects' from 256.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#ifndef SKINKMAX_ULTRA_H
#define SKINKMAX_ULTRA_H

#define ULTRA_VOICES		14
#define ULTRA_MUSIC_VOICES	8
#define ULTRA_SFX_PROGRAM_FIRST	256

/* drv_ultra's options for them, MikMod_Init's */
#define ULTRA_STR_(n)		#n
#define ULTRA_STR(n)		ULTRA_STR_(n)
#define ULTRA_OPTIONS		"voices=" ULTRA_STR (ULTRA_VOICES) \
				",music=" ULTRA_STR (ULTRA_MUSIC_VOICES)

#endif
