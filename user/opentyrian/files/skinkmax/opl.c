/*
 * OpenTyrian on Skink Max: the music on a real OPL3, in place of
 * src/opl.c's emulated one, through libopl3.
 *
 * The game's Loudness player writes an OPL2's registers, as it did on
 * DOS, from the sound callback, which still times the music. The chip
 * runs in its OPL3 mode, so that it has two things an OPL2 hasn't: the
 * channels' outputs, turned off to silence the music when the game stops
 * it, and on again when it plays (an OPL2's music goes to both); and the
 * music's volume, which was the emulator's samples' scale, here added to
 * the attenuation of the operators heard, 0.75 dB a step. An OPL2's
 * waveform select enable (register 1, bit 5) is kept by masking the
 * waveforms written, as the OPL3 mode ignores it.
 *
 * Each write waits as the AdLib's documentation has it, 3.3 us after the
 * address and 23 us after the data (the times ScummVM's driver for a real
 * chip, audio/opl2lpt.cpp, waits too): 14 and 96 ISA accesses' time, the
 * port's write and 13 or 95 more, spun on the clock by libopl3. The
 * kernel resets the chip as the game exits, or is killed.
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

#include "opl.h"

#include "logging.h"

#include <errno.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

#include <libopl3.h>

static int opened;

/* The game's calls come from the sound thread and, loading a song, from
 * its own: one write (an address and its data) at a time */
static pthread_mutex_t chip_lock = PTHREAD_MUTEX_INITIALIZER;

static Bit8u reg[256];         /* bank 0 as the game wrote it */
static unsigned attenuation;   /* added to the operators heard, in steps */
static int muted = 1;

/* The operators' register offsets, a channel's modulator then carrier */
static const Bit8u op_offset[9][2] = {
	{ 0x00, 0x03 }, { 0x01, 0x04 }, { 0x02, 0x05 },
	{ 0x08, 0x0b }, { 0x09, 0x0c }, { 0x0a, 0x0d },
	{ 0x10, 0x13 }, { 0x11, 0x14 }, { 0x12, 0x15 },
};

static void chip_write(unsigned bank, Bit8u index, Bit8u value)
{
	opl3_write(bank << 8 | index, value, 13, 95);
}

/* Whether operator op (0 modulator, 1 carrier) of channel ch is heard:
 * a carrier always; a modulator in additive connection; in rhythm mode,
 * the hi-hat and tom-tom, channels 7 and 8's modulators, and not the
 * bass drum's, channel 6's */
static int heard(int ch, int op)
{
	if (op == 1)
		return 1;
	if ((reg[0xbd] & 0x20) && ch >= 6)
		return ch != 6;
	return reg[0xc0 + ch] & 1;
}

static void put_level(int ch, int op)
{
	Bit8u r = 0x40 + op_offset[ch][op];
	unsigned level = reg[r] & 0x3f;

	if (heard(ch, op))
	{
		level += attenuation;
		if (level > 0x3f)
			level = 0x3f;
	}
	chip_write(0, r, (Bit8u)((reg[r] & 0xc0) | level));
}

static void put_channel(int ch)
{
	put_level(ch, 0);
	put_level(ch, 1);
}

/* Feedback and connection as written; both outputs on unless muted */
static void put_output(int ch)
{
	chip_write(0, (Bit8u)(0xc0 + ch), (Bit8u)((reg[0xc0 + ch] & 0x0f) | (muted ? 0 : 0x30)));
}

/* Operator offset r's channel and operator; false for none */
static int op_of(unsigned r, int *ch, int *op)
{
	for (int c = 0; c < 9; c++)
	{
		for (int o = 0; o < 2; o++)
		{
			if (op_offset[c][o] == r)
			{
				*ch = c;
				*op = o;
				return 1;
			}
		}
	}
	return 0;
}

static void write_locked(Bitu idx, Bit8u val)
{
	unsigned r = idx & 0xff;
	int ch, op;

	if (idx > 0xff)
	{
		chip_write(1, (Bit8u)r, val);
		return;
	}
	reg[r] = val;
	if (r >= 0x40 && r <= 0x55 && op_of(r - 0x40, &ch, &op))
		put_level(ch, op);
	else if (r >= 0xc0 && r <= 0xc8)
	{
		put_output((int)r - 0xc0);
		put_channel((int)r - 0xc0);
	}
	else if (r >= 0xe0 && r <= 0xf5)
		chip_write(0, (Bit8u)r, (reg[1] & 0x20) ? (val & 3) : 0);
	else if (r == 0xbd)
	{
		chip_write(0, 0xbd, val);
		for (ch = 6; ch < 9; ch++)
			put_channel(ch);
	}
	else
		chip_write(0, (Bit8u)r, val);
}

/* Every channel off and quiet, both banks */
static void silence(void)
{
	for (unsigned bank = 0; bank < 2; bank++)
	{
		for (int ch = 0; ch < 9; ch++)
		{
			chip_write(bank, (Bit8u)(0xb0 + ch), 0);
			chip_write(bank, (Bit8u)(0xc0 + ch), 0);
			chip_write(bank, (Bit8u)(0x40 + op_offset[ch][0]), 0x3f);
			chip_write(bank, (Bit8u)(0x40 + op_offset[ch][1]), 0x3f);
		}
	}
	chip_write(0, 0xbd, 0);
}

static void open_chip(void)
{
	opened = 1;
	if (opl3_open() < 0)
		logWarn("/dev/opl3: %s; no music", strerror(errno));
}

/* The chip reset, as the game asks before each song */
void adlib_init(Bit32u samplerate)
{
	(void)samplerate;
	pthread_mutex_lock(&chip_lock);
	if (!opened)
		open_chip();
	chip_write(1, 0x05, 0x01); /* OPL3 mode */
	chip_write(1, 0x04, 0x00); /* no four-operator channels */
	silence();
	/* What silence() left; the player sets the rest before playing */
	memset(reg, 0, sizeof(reg));
	for (int ch = 0; ch < 9; ch++)
	{
		reg[0x40 + op_offset[ch][0]] = 0x3f;
		reg[0x40 + op_offset[ch][1]] = 0x3f;
		put_output(ch);
	}
	write_locked(0x01, 0);
	write_locked(0x08, 0);
	pthread_mutex_unlock(&chip_lock);
}

void adlib_write(Bitu idx, Bit8u val)
{
	pthread_mutex_lock(&chip_lock);
	write_locked(idx, val);
	pthread_mutex_unlock(&chip_lock);
}

/* The chip plays to the card itself: the emulator's samples are silence */
void adlib_getsample(Bit16s *sndptr, Bits numsamples)
{
	memset(sndptr, 0, sizeof(*sndptr) * (size_t)numsamples);
}

/* The music's volume, as loudness.c's scale of the emulator's samples:
 * 255 full, each step down 30/255 dB quieter; 0 silent */
void adlib_set_volume(Bit8u volume)
{
	unsigned steps = ((255u - volume) * 40u + 127u) / 255u;
	int now_muted = volume == 0;

	pthread_mutex_lock(&chip_lock);
	if (steps != attenuation)
	{
		attenuation = steps;
		for (int ch = 0; ch < 9; ch++)
			put_channel(ch);
	}
	if (now_muted != muted)
	{
		muted = now_muted;
		for (int ch = 0; ch < 9; ch++)
			put_output(ch);
	}
	pthread_mutex_unlock(&chip_lock);
}
