/*
 * NXEngine-evo on Skink Max: the parts of SDL_mixer the game uses, in
 * its place (mixer.c): 16-bit stereo channels at one rate, and a hook
 * the music is made in, mixed on SDL_skinkmax.c's ALSA thread. No music
 * files: the game's own (Organya) music comes through the hook, and its
 * Ogg soundtracks, which need files Cave Story's freeware release
 * doesn't have, aren't played.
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

#ifndef SKINKMAX_SDL_MIXER_H
#define SKINKMAX_SDL_MIXER_H

#include "SDL.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SDL_MIXER_PATCHLEVEL 4
#define MIX_INIT_OGG 0x00000010
#define MIX_MAX_VOLUME 128

typedef struct Mix_Chunk
{
	int allocated;
	Uint8 *abuf;
	Uint32 alen;
	Uint8 volume;
} Mix_Chunk;

typedef struct Mix_Music Mix_Music;

int Mix_Init(int flags);
/* The game's SAMPLE_RATE: the rate the sound card plays nearest the
 * effects' own, 22050 Hz; nearest 44100 without the GUS, when the music is
 * synthesised here too */
Uint32 Mix_SampleRate(void);
void Mix_Quit(void);
/* 16-bit stereo, at the rate asked for */
int Mix_OpenAudioDevice(int frequency, Uint16 format, int channels,
						int chunksize, const char *device,
						int allowed_changes);
int Mix_OpenAudio(int frequency, Uint16 format, int channels, int chunksize);
void Mix_CloseAudio(void);
#define Mix_GetError SDL_GetError

int Mix_AllocateChannels(int numchans);
/* The chunk's samples as they are, not copied */
Mix_Chunk *Mix_QuickLoad_RAW(Uint8 *mem, Uint32 len);
void Mix_FreeChunk(Mix_Chunk *chunk);
int Mix_PlayChannel(int channel, Mix_Chunk *chunk, int loops);
int Mix_HaltChannel(int channel);
void Mix_Pause(int channel);
void Mix_Resume(int channel);
int Mix_Volume(int channel, int volume);
/* Called on the sound thread, as a channel's chunk ends */
void Mix_ChannelFinished(void (*channel_finished)(int channel));

/* Called on the sound thread for each period's music */
void Mix_HookMusic(void (*mix_func)(void *udata, Uint8 *stream, int len),
				   void *arg);

/* Music from files: none (see above) */
Mix_Music *Mix_LoadMUS(const char *file);
void Mix_FreeMusic(Mix_Music *music);
int Mix_PlayMusic(Mix_Music *music, int loops);
int Mix_HaltMusic(void);
void Mix_PauseMusic(void);
void Mix_ResumeMusic(void);
int Mix_VolumeMusic(int volume);
int Mix_SetMusicPosition(double position);
void Mix_HookMusicFinished(void (*music_finished)(void));

#ifdef __cplusplus
}
#endif

#endif
