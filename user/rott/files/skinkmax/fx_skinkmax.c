/*
 * Rise of the Triad (Taradino) on Skink Max: the sound effects, in place
 * of rott/fx_mixer.c's SDL_mixer. Taradino's FX_ interface (eight
 * channels the game picks by number) on jfaudiolib's, the shared library
 * Duke Nukem 3D's also on: on the GUS's voices, the card mixing them, or
 * without one Apogee's own multivoc mixer, which the DOS game used, with
 * its pitch shifts, out through ALSA. The sounds stay in the WAD's cache,
 * as the DOS game played them, and play as they are (Creative Voice or
 * WAVE).
 *
 * Copyright (C) 1994-1995 Apogee Software, Ltd.
 * Copyright (C) 2023 Fabian Greffrath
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

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "rt_def.h"
#include "w_wad.h"
#include "z_zone.h"

#include "fx_man.h"
#include "rt_sound.h"

#include "snd_tables.h"

#include "sndcards.h" /* jfaudiolib's: ASS_AutoDetect */

/* jfaudiolib's, under its own names (rottrename.h renames the game's) */
#define JF(name) __asm__(#name)
const char *JF_FX_ErrorString(int ErrorNumber) JF(FX_ErrorString);
int JF_FX_Init(int SoundCard, int numvoices, int *numchannels, int *samplebits,
			   int *mixrate, void *initdata) JF(FX_Init);
int JF_FX_Shutdown(void) JF(FX_Shutdown);
const char *JF_FX_GetCurrentDriverName(void) JF(FX_GetCurrentDriverName);
void JF_FX_SetVolume(int volume) JF(FX_SetVolume);
void JF_FX_SetReverseStereo(int setting) JF(FX_SetReverseStereo);
int JF_FX_GetReverseStereo(void) JF(FX_GetReverseStereo);
int JF_FX_SetPan(int handle, int vol, int left, int right) JF(FX_SetPan);
int JF_FX_SetPitch(int handle, int pitchoffset) JF(FX_SetPitch);
int JF_FX_Pan3D(int handle, int angle, int distance) JF(FX_Pan3D);
int JF_FX_SoundActive(int handle) JF(FX_SoundActive);
int JF_FX_StopSound(int handle) JF(FX_StopSound);
int JF_FX_PlayAuto3D(char *ptr, unsigned int length, int pitchoffset,
					 int angle, int distance, int priority,
					 unsigned int callbackval) JF(FX_PlayAuto3D);

#define MAX_CHANNELS 8

#define CHECK_HANDLE(handle) \
	if ((handle) < 0 || (handle) >= MAX_CHANNELS) \
		return (FX_Error);

/* A sound as the WAD has it */
typedef struct
{
	char *data;
	unsigned int length;
} sample_t;

static struct
{
	sound_t *sfx;
	int voice; /* jfaudiolib's handle */
	int x, y;
} channels[MAX_CHANNELS];

static int FX_Installed = 0;
static int fx_error = FX_Ok;

void FX_SetReverb(int reverb)
{
	(void)reverb;
}

void FX_SetVolume(int volume)
{
	if (FX_Installed)
		JF_FX_SetVolume(volume);
}

char *FX_ErrorString(int ErrorNumber)
{
	(void)ErrorNumber;
	return (char *)JF_FX_ErrorString(fx_error);
}

int FX_StopSound(int handle)
{
	CHECK_HANDLE(handle);

	if (channels[handle].sfx)
	{
		JF_FX_StopSound(channels[handle].voice);

		if (channels[handle].sfx->count)
		{
			channels[handle].sfx->count--;
		}

		memset(&channels[handle], 0, sizeof(channels[handle]));
	}

	return FX_Ok;
}

int FX_SetupCard(void)
{
	int channels_out = 2, bits = 16, rate = 48000;
	int status;

	/* The GUS when there's one, ALSA when there isn't */
	status = JF_FX_Init(ASS_AutoDetect, MAX_CHANNELS, &channels_out, &bits,
						&rate, NULL);
	if (status != FX_Ok)
	{
		fx_error = status;
		fprintf(stderr, "\n Couldn't open the sound: %s",
				JF_FX_ErrorString(status));
		return FX_Error;
	}

	if (!strcmp(JF_FX_GetCurrentDriverName(), "GUS"))
		printf("\n Configured audio device: GUS, %d voices.", MAX_CHANNELS);
	else
		printf("\n Configured audio device with %.1f kHz (S%d), %d channels.",
			   (float)rate / 1000, bits, channels_out);

	FX_Installed = true;

	return FX_Ok;
}

int FX_Shutdown(void)
{
	if (FX_Installed)
	{
		JF_FX_Shutdown();
		FX_Installed = 0;
	}

	return FX_Ok;
}

extern int SoundNumber(int x);

int FX_Init(void)
{
	int i;

	printf("\n Precaching all sound effects... ");
	for (i = 0; i < SD_LASTSOUND; i++)
	{
		int snd = SoundNumber(i);

		if (snd >= 0)
		{
			sample_t *s = malloc(sizeof(*s));

			if (!s)
				break;
			s->data = W_CacheLumpNum(snd, PU_STATIC, CvtNull, 1);
			s->length = W_LumpLength(snd);
			sounds[i].chunk = s;
		}
	}
	printf("done.");

	return FX_Ok;
}

int FX_SetCallBack(void (*function)(unsigned long))
{
	(void)function;
	return FX_Ok;
}

void FX_SetReverseStereo(int setting)
{
	if (FX_Installed)
		JF_FX_SetReverseStereo(setting);
}

int FX_GetReverseStereo(void)
{
	return FX_Installed ? JF_FX_GetReverseStereo() : 0;
}

int FX_SoundActive(int handle)
{
	CHECK_HANDLE(handle);

	return channels[handle].sfx ? JF_FX_SoundActive(channels[handle].voice)
								: 0;
}

int FX_VoiceAvailable(int priority)
{
	int i;
	int min_prio = 255, min_chan = -1;

	for (i = 0; i < MAX_CHANNELS; i++)
	{
		if (!channels[i].sfx || !FX_SoundActive(i))
		{
			return i;
		}

		if (channels[i].sfx->priority < min_prio)
		{
			min_prio = channels[i].sfx->priority;
			min_chan = i;
		}
	}

	if (priority > min_prio)
	{
		return min_chan;
	}

	return -1;
}

int FX_Play(int handle, int sndnum, int pitchoffset, int angle, int distance,
			int priority)
{
	sample_t *s;
	int voice;

	CHECK_HANDLE(handle);

	FX_StopSound(handle);

	s = sounds[sndnum].chunk;
	if (!FX_Installed || !s)
		return -1;

	voice = JF_FX_PlayAuto3D(s->data, s->length, pitchoffset, angle, distance,
							 priority, (unsigned int)sndnum);
	if (voice < 0)
		return -1;

	sounds[sndnum].count++;
	channels[handle].sfx = &sounds[sndnum];
	channels[handle].voice = voice;

	return handle;
}

int FX_SetXY(int handle, int x, int y)
{
	CHECK_HANDLE(handle);

	channels[handle].x = x;
	channels[handle].y = y;

	return FX_Ok;
}

int FX_SetPitch(int handle, int pitchoffset)
{
	CHECK_HANDLE(handle);

	if (channels[handle].sfx)
		JF_FX_SetPitch(channels[handle].voice, pitchoffset);

	return FX_Ok;
}

int FX_Pan3D(int handle, int angle, int distance)
{
	CHECK_HANDLE(handle);

	if (channels[handle].sfx)
		JF_FX_Pan3D(channels[handle].voice, angle, distance);

	return FX_Ok;
}

int FX_SetPan(int handle, int vol, int left, int right)
{
	CHECK_HANDLE(handle);

	if (channels[handle].sfx)
		JF_FX_SetPan(channels[handle].voice, vol, left, right);

	return FX_Ok;
}

int FX_StopAllSounds(void)
{
	int i;

	for (i = 0; i < MAX_CHANNELS; i++)
	{
		FX_StopSound(i);
	}

	return FX_Ok;
}

int FX_AllSoundsRTP(void)
{
	int i;

	for (i = 0; i < MAX_CHANNELS; i++)
	{
		if (FX_SoundActive(i))
		{
			if (channels[i].x | channels[i].y)
			{
				SD_PanRTP(i, channels[i].x, channels[i].y);
			}
		}
		else
		{
			FX_StopSound(i);
		}
	}

	return FX_Ok;
}
