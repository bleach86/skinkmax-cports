/*
 * gus_vol.c: a voice's volume, from its note's velocity, its channel's
 * volume and expression, as General MIDI has them: each its value over
 * 127 squared, 40 dB for a tenth (General MIDI Level 2's and DLS's curve,
 * a SoundFont's default modulators' too); and the master volume, a game's
 * music slider, in proportion, 20 dB for a tenth. In place of
 * Linux's OSS driver's gus_vol.c, which adds the channel's volume to a
 * product of the others, so that quiet notes and quiet parts played nearly
 * as loud as the rest.
 *
 * This library is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
 * General Public License for more details.
 */

#include <math.h>

#include "synth.h"

/* The GF1's volumes are logarithmic: 256 to a doubling, 6 dB */
#define FULL 4095

/* Each value's attenuation */
static short attenuation[128];
static int master;

void gus_vol_init(void)
{
	int i;

	attenuation[0] = FULL;
	for (i = 1; i < 128; i++)
		attenuation[i] = lround(512 * log2(127.0 / i));
	master = 0;
}

void gus_set_master_volume(int level)
{
	master = level > 0 ? lround(256 * log2(16383.0 / level)) : FULL;
}

unsigned short gus_volume(int velocity, int volume, int expression)
{
	int v = FULL - master - attenuation[velocity & 127] -
	    attenuation[volume & 127] - attenuation[expression & 127];

	return v > 0 ? v : 0;
}
