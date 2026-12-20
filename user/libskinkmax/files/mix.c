/*
 * libskinkmax: a game's sounds mixed, for its digital sound. See
 * libskinkmax.h. From the mixers of the Doom and Heretic ports, which had
 * one each.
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

#include <stdlib.h>
#include <string.h>

#include "libskinkmax.h"

#define VOICES_MAX 64
#define PERIOD_MAX 1024
#define ONE ((uint64_t)1 << 32)

struct SM_Sound
{
	int rate;
	uint32_t frames;
	int16_t samples[];
};

typedef struct
{
	const SM_Sound *sound; /* NULL: silent */
	uint64_t pos;		   /* 32.32, in the sound's samples */
	uint64_t step;		   /* 32.32, of them a frame */
	int left, right;	   /* 0 to 256 */
} voice_t;

static voice_t voice[VOICES_MAX];
static int voices, mix_rate;

static void mix_voice(voice_t *v, int32_t *acc, int n)
{
	const int16_t *s = v->sound->samples;
	uint32_t frames = v->sound->frames;
	int32_t left = v->left, right = v->right;
	uint64_t pos = v->pos, step = v->step, end = (uint64_t)frames << 32;
	uint64_t have = (end - pos + step - 1) / step;
	int i;

	if (have < (uint64_t)n)
		n = (int)have;
	if (step == ONE && !(pos & (ONE - 1)))
	{
		const int16_t *p = s + (pos >> 32);

		for (i = 0; i < n; i++)
		{
			acc[i * 2] += (p[i] * left) >> 8;
			acc[i * 2 + 1] += (p[i] * right) >> 8;
		}
		pos += (uint64_t)n << 32;
	}
	else
	{
		for (i = 0; i < n; i++, pos += step)
		{
			uint32_t at = (uint32_t)(pos >> 32);
			int32_t a = s[at], b = at + 1 < frames ? s[at + 1] : a;

			/* In 64 bits: neighbours can be a whole 16 bits apart */
			a += (int32_t)(((int64_t)(b - a) * (int32_t)((uint32_t)pos >> 16)) >> 16);
			acc[i * 2] += (a * left) >> 8;
			acc[i * 2 + 1] += (a * right) >> 8;
		}
	}
	v->pos = pos;
	if (pos >= end)
		v->sound = NULL;
}

static void fill(void *user, int16_t *buf, int frames)
{
	static int32_t acc[PERIOD_MAX * 2];
	int i;

	(void)user;
	memset(acc, 0, sizeof(*acc) * 2 * (size_t)frames);
	for (i = 0; i < voices; i++)
		if (voice[i].sound)
			mix_voice(&voice[i], acc, frames);
	for (i = 0; i < frames * 2; i++)
	{
		int32_t s = acc[i];

		buf[i] = (int16_t)(s > INT16_MAX ? INT16_MAX : s < INT16_MIN ? INT16_MIN
																	 : s);
	}
}

int SM_MixOpen(int rate, int nvoices)
{
	int period = 64;

	rate = SM_AudioRate(rate);
	/* About 12 ms: 128 frames at 11025 Hz, 512 at 48000 */
	while (period * 170 < rate && period < PERIOD_MAX)
		period *= 2;
	memset(voice, 0, sizeof(voice));
	voices = nvoices < VOICES_MAX ? nvoices : VOICES_MAX;
	mix_rate = rate;
	if (SM_AudioOpen(rate, 2, period, 4, fill, NULL) != 0)
	{
		voices = 0;
		return -1;
	}
	return 0;
}

void SM_MixClose(void)
{
	SM_AudioClose();
	voices = 0;
}

SM_Sound *SM_SoundNew(const void *samples, int frames, int bits, int rate)
{
	SM_Sound *s;
	int i;

	if (frames <= 0 || rate <= 0 || (bits != 8 && bits != 16))
		return NULL;
	s = malloc(sizeof(*s) + sizeof(*s->samples) * (size_t)frames);
	if (!s)
		return NULL;
	s->rate = rate;
	s->frames = (uint32_t)frames;
	if (bits == 16)
		memcpy(s->samples, samples, sizeof(*s->samples) * (size_t)frames);
	else
		for (i = 0; i < frames; i++)
			s->samples[i] = (int16_t)((((const uint8_t *)samples)[i] - 128) * 256);
	return s;
}

void SM_SoundFree(SM_Sound *s)
{
	int i;

	if (!s)
		return;
	SM_AudioLock();
	for (i = 0; i < voices; i++)
		if (voice[i].sound == s)
			voice[i].sound = NULL;
	SM_AudioUnlock();
	free(s);
}

static int volume(int v)
{
	return v < 0 ? 0 : v > 256 ? 256
							   : v;
}

void SM_MixPlay(int v, const SM_Sound *s, uint32_t pitch, int left, int right)
{
	uint64_t step;

	if (v < 0 || v >= voices || !s)
		return;
	step = (uint64_t)s->rate * pitch;
	if (step == 0 || step >> 47)
		return;
	step = (step << 16) / (unsigned)mix_rate;
	SM_AudioLock();
	voice[v].sound = s;
	voice[v].pos = 0;
	voice[v].step = step;
	voice[v].left = volume(left);
	voice[v].right = volume(right);
	SM_AudioUnlock();
}

void SM_MixVolume(int v, int left, int right)
{
	if (v < 0 || v >= voices)
		return;
	SM_AudioLock();
	voice[v].left = volume(left);
	voice[v].right = volume(right);
	SM_AudioUnlock();
}

void SM_MixStop(int v)
{
	if (v < 0 || v >= voices)
		return;
	SM_AudioLock();
	voice[v].sound = NULL;
	SM_AudioUnlock();
}

int SM_MixPlaying(int v)
{
	int playing;

	if (v < 0 || v >= voices)
		return 0;
	SM_AudioLock();
	playing = voice[v].sound != NULL;
	SM_AudioUnlock();
	return playing;
}
