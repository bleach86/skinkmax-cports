/*
 * NXEngine-evo on Skink Max: the parts of SDL_mixer the game uses
 * (SDL_mixer.h). Each period, as SDL_mixer makes it: the music hook's
 * samples, then each playing channel's added at its volume, clipped;
 * a channel whose chunk has ended calls the game back, on the sound
 * thread, as SDL_mixer's do.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 */

#include <libskinkmax.h>
#include <unistd.h>

#include "SDL_mixer.h"

#define MAX_CHANNELS 64

struct channel
{
	Mix_Chunk *chunk; /* NULL when not playing */
	Uint32 pos;		  /* in bytes */
	int loops;		  /* more times to play it; -1 for ever */
	int paused;
	int volume;
};

static struct channel channels[MAX_CHANNELS];
static int num_channels = 8;
static int audio_open;
static void (*finished)(int channel);
static void (*music_hook)(void *udata, Uint8 *stream, int len);
static void *music_arg;

/* A channel's chunk has ended: free for another, and the game told */
static void done(int c)
{
	channels[c].chunk = NULL;
	if (finished)
		finished(c);
}

static void fill(void *user, int16_t *stereo, int frames)
{
	int c, i, n = frames * 2;

	(void)user;
	memset(stereo, 0, (size_t)n * sizeof(Sint16));
	if (music_hook)
		music_hook(music_arg, (Uint8 *)stereo, n * (int)sizeof(Sint16));

	for (c = 0; c < num_channels; c++)
	{
		struct channel *ch = &channels[c];
		int volume;

		if (!ch->chunk || ch->paused)
			continue;
		volume = ch->chunk->volume * ch->volume / MIX_MAX_VOLUME;
		for (i = 0; i < n && ch->chunk;)
		{
			const Sint16 *from = (const Sint16 *)(ch->chunk->abuf + ch->pos);
			int left = (int)((ch->chunk->alen - ch->pos) / sizeof(Sint16));
			int k, m = n - i < left ? n - i : left;

			for (k = 0; k < m; k++, i++)
			{
				int v = stereo[i] + from[k] * volume / MIX_MAX_VOLUME;

				stereo[i] = (Sint16)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
			}
			ch->pos += (Uint32)m * sizeof(Sint16);
			if (ch->pos >= ch->chunk->alen)
			{
				ch->pos = 0;
				if (ch->loops == 0)
					done(c);
				else if (ch->loops > 0)
					ch->loops--;
			}
		}
	}
}

int Mix_Init(int flags)
{
	(void)flags;
	return 0;
}

Uint32 Mix_SampleRate(void)
{
	static int rate;

	if (!rate)
		rate = SM_AudioRate(access("/dev/gus", R_OK | W_OK) == 0 ? 22050 : 44100);
	return (Uint32)rate;
}

void Mix_Quit(void)
{
}

int Mix_OpenAudioDevice(int frequency, Uint16 format, int channels_,
						int chunksize, const char *device, int allowed_changes)
{
	int c;

	(void)chunksize;
	(void)device;
	(void)allowed_changes;
	if (format != AUDIO_S16SYS || channels_ != 2)
	{
		SDL_SetError("only 16-bit stereo");
		return -1;
	}
	for (c = 0; c < MAX_CHANNELS; c++)
		channels[c].volume = MIX_MAX_VOLUME;
	/* Short periods, as the music is made a period at a time */
	if (SM_AudioOpen(frequency, 2, frequency > 24000 ? 256 : 128, 4, fill,
					 NULL) < 0)
	{
		SDL_SetError("no sound");
		return -1;
	}
	audio_open = 1;
	return 0;
}

int Mix_OpenAudio(int frequency, Uint16 format, int channels_, int chunksize)
{
	return Mix_OpenAudioDevice(frequency, format, channels_, chunksize, NULL, 0);
}

void Mix_CloseAudio(void)
{
	if (!audio_open)
		return;
	SM_AudioClose();
	audio_open = 0;
}

int Mix_AllocateChannels(int numchans)
{
	if (numchans < 0)
		return num_channels;
	SM_AudioLock();
	num_channels = numchans < MAX_CHANNELS ? numchans : MAX_CHANNELS;
	SM_AudioUnlock();
	return num_channels;
}

Mix_Chunk *Mix_QuickLoad_RAW(Uint8 *mem, Uint32 len)
{
	Mix_Chunk *chunk = calloc(1, sizeof(*chunk));

	if (!chunk)
	{
		SDL_SetError("out of memory");
		return NULL;
	}
	chunk->abuf = mem;
	chunk->alen = len & ~3u; /* whole stereo frames */
	chunk->volume = MIX_MAX_VOLUME;
	return chunk;
}

void Mix_FreeChunk(Mix_Chunk *chunk)
{
	int c;

	if (!chunk)
		return;
	/* Stopped wherever it's playing, without calling the game back, as
	 * SDL_mixer stops it */
	SM_AudioLock();
	for (c = 0; c < MAX_CHANNELS; c++)
	{
		if (channels[c].chunk == chunk)
			channels[c].chunk = NULL;
	}
	SM_AudioUnlock();
	if (chunk->allocated)
		free(chunk->abuf);
	free(chunk);
}

int Mix_PlayChannel(int channel, Mix_Chunk *chunk, int loops)
{
	if (!chunk)
	{
		SDL_SetError("no chunk");
		return -1;
	}
	SM_AudioLock();
	if (channel < 0)
	{
		for (channel = 0; channel < num_channels; channel++)
		{
			if (!channels[channel].chunk)
				break;
		}
		if (channel == num_channels)
		{
			SM_AudioUnlock();
			SDL_SetError("no free channels");
			return -1;
		}
	}
	else if (channel >= num_channels)
	{
		SM_AudioUnlock();
		SDL_SetError("no channel %d", channel);
		return -1;
	}
	channels[channel].chunk = chunk;
	channels[channel].pos = 0;
	channels[channel].loops = loops;
	channels[channel].paused = 0;
	SM_AudioUnlock();
	return channel;
}

int Mix_HaltChannel(int channel)
{
	int c;

	SM_AudioLock();
	for (c = 0; c < num_channels; c++)
	{
		if ((channel < 0 || c == channel) && channels[c].chunk)
			done(c);
	}
	SM_AudioUnlock();
	return 0;
}

void Mix_Pause(int channel)
{
	int c;

	SM_AudioLock();
	for (c = 0; c < num_channels; c++)
	{
		if (channel < 0 || c == channel)
			channels[c].paused = 1;
	}
	SM_AudioUnlock();
}

void Mix_Resume(int channel)
{
	int c;

	SM_AudioLock();
	for (c = 0; c < num_channels; c++)
	{
		if (channel < 0 || c == channel)
			channels[c].paused = 0;
	}
	SM_AudioUnlock();
}

int Mix_Volume(int channel, int volume)
{
	int c, old = channels[channel < 0 ? 0 : channel].volume;

	if (volume < 0)
		return old;
	if (volume > MIX_MAX_VOLUME)
		volume = MIX_MAX_VOLUME;
	SM_AudioLock();
	for (c = 0; c < MAX_CHANNELS; c++)
	{
		if (channel < 0 || c == channel)
			channels[c].volume = volume;
	}
	SM_AudioUnlock();
	return old;
}

void Mix_ChannelFinished(void (*channel_finished)(int channel))
{
	SM_AudioLock();
	finished = channel_finished;
	SM_AudioUnlock();
}

void Mix_HookMusic(void (*mix_func)(void *udata, Uint8 *stream, int len),
				   void *arg)
{
	SM_AudioLock();
	music_hook = mix_func;
	music_arg = arg;
	SM_AudioUnlock();
}

/* ---------------------------------------------------------- music files */

Mix_Music *Mix_LoadMUS(const char *file)
{
	SDL_SetError("%s: music files aren't played here", file);
	return NULL;
}

void Mix_FreeMusic(Mix_Music *music)
{
	(void)music;
}

int Mix_PlayMusic(Mix_Music *music, int loops)
{
	(void)music;
	(void)loops;
	SDL_SetError("music files aren't played here");
	return -1;
}

int Mix_HaltMusic(void)
{
	return 0;
}

void Mix_PauseMusic(void)
{
}

void Mix_ResumeMusic(void)
{
}

int Mix_VolumeMusic(int volume)
{
	(void)volume;
	return MIX_MAX_VOLUME;
}

int Mix_SetMusicPosition(double position)
{
	(void)position;
	return -1;
}

void Mix_HookMusicFinished(void (*music_finished)(void))
{
	(void)music_finished;
}
