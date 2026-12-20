/*
 * libgus on Skink Max: the PC speaker on a voice of the GUS
 * (gusspeaker.h). Chocolate Keen's, Omnispeak's, Cosmo's and Wolfenstein
 * 3D's Skink Max ports each had a copy.
 *
 * This library is free software; you can redistribute it and/or modify
 * it under the terms of the GNU Library General Public License as
 * published by the Free Software Foundation; either version 2 of the
 * License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
 * Library General Public License for more details.
 */

#include "gusspeaker.h"

#include <errno.h>
#include <string.h>

#include "dosgus.h"

/* Timer 1's rate, at whose ticks the queued commands reach the card, and
   the queue's length, for gus_speaker_open */
#define TICKS_PER_SECOND 140
#define QUEUE_SIZE 4096
#define VOICES 14

/* One cycle of the wave, played at this many times the tone's frequency */
#define WAVE_LENGTH 16
#define VOLUME (16384 / 4)
/* Centred */
#define PAN (7 << 10)

static int started, opened;
static int speaker_voice;
static unsigned int playing; /* the tone the voice plays, 0: silent */

int gus_speaker_start(int voice, unsigned int program)
{
	uint8_t square[WAVE_LENGTH + 1];
	gus_wave_t wave;
	gus_layer_t layer;
	gus_instrument_t instrument;
	int i, ok;

	for (i = 0; i < WAVE_LENGTH; i++)
		square[i] = i < WAVE_LENGTH / 2 ? 0xff : 0x01;
	/* The card blends the last toward the one after it */
	square[WAVE_LENGTH] = square[0];
	memset(&wave, 0, sizeof(wave));
	memset(&layer, 0, sizeof(layer));
	memset(&instrument, 0, sizeof(instrument));
	wave.format = GUS_WAVE_INVERT | GUS_WAVE_LOOP;
	wave.begin.ptr = square;
	wave.size = sizeof(square);
	wave.loop_start = 0;
	wave.loop_end = WAVE_LENGTH << 4;
	layer.wave = &wave;
	instrument.mode = layer.mode = wave.mode = GUS_INSTR_SIMPLE;
	instrument.number.instrument = program;
	instrument.info.layer = &layer;

	__gus_lock();
	ok = gus_memory_alloc(&instrument) == 0;
	if (ok) {
		/* Looping silently until the speaker sounds */
		gus_do_voice_start(voice, program, 1000 * WAVE_LENGTH, 0, PAN);
		gus_do_flush();
		speaker_voice = voice;
		playing = 0;
		started = 1;
	}
	__gus_unlock();

	if (!ok) {
		errno = ENOMEM;
		return -1;
	}
	return 0;
}

void gus_speaker_tone(unsigned int frequency)
{
	__gus_lock();
	if (started && frequency != playing) {
		if (frequency == 0)
			gus_do_voice_volume(speaker_voice, 0);
		else {
			gus_do_voice_frequency(speaker_voice,
			                       frequency * WAVE_LENGTH);
			if (playing == 0)
				gus_do_voice_volume(speaker_voice, VOLUME);
		}
		gus_do_flush();
		playing = frequency;
	}
	__gus_unlock();
}

void gus_speaker_stop(void)
{
	gus_speaker_tone(0);
	__gus_lock();
	started = 0;
	__gus_unlock();
}

int gus_speaker_open(void)
{
	int err;

	if (opened)
		return 0;
	if (gus_open(0, QUEUE_SIZE, 0) < 0)
		return -1;

	__gus_lock();
	gus_reset(VOICES, 0);
	gus_do_tempo(TICKS_PER_SECOND);
	__gus_unlock();

	if (gus_speaker_start(0, 1) != 0) {
		err = errno;
		gus_close(0);
		errno = err;
		return -1;
	}
	opened = 1;
	return 0;
}

void gus_speaker_close(void)
{
	if (!opened)
		return;
	gus_speaker_stop();
	gus_close(0);
	opened = 0;
}
