/*
 * Rise of the Triad (Taradino) on Skink Max: the music, in place of
 * rott/dukemusc.c, sdlmusic.c and adlmusic.c. Taradino's MUSIC_ interface
 * on jfaudiolib's, the shared library Duke Nukem 3D's also on: Apogee's
 * own MIDI player, its songs played on Skink Max's GUS by libgusmidi,
 * beside the effects, as the DOS game played them on an UltraSound, or on
 * the OPL3 chip by AL_MIDI, with the instruments of Rise of the Triad's
 * source release (gmtimbre.c), as it played them on an FM card. Music
 * mode 1, Taradino's General MIDI, is the GUS (the chip without one); 2,
 * its AdLib music, the chip, which the menu's ADLIB MUSIC switches to;
 * 0 none.
 *
 * Copyright (C) 1994-1995 Apogee Software, Ltd.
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

#include "music.h"

#include "sndcards.h" /* jfaudiolib's: ASS_GUS, ASS_OPL3 */

/* jfaudiolib's, under its own names (rottrename.h renames the game's) */
typedef struct
{
	unsigned int tickposition;
	unsigned int milliseconds;
	unsigned int measure;
	unsigned int beat;
	unsigned int tick;
} jf_songposition;

#define JF(name) __asm__(#name)
const char *JF_MUSIC_ErrorString(int ErrorNumber) JF(MUSIC_ErrorString);
int JF_MUSIC_Init(int SoundCard, const char *params) JF(MUSIC_Init);
int JF_MUSIC_Shutdown(void) JF(MUSIC_Shutdown);
void JF_MUSIC_SetVolume(int volume) JF(MUSIC_SetVolume);
int JF_MUSIC_SongPlaying(void) JF(MUSIC_SongPlaying);
void JF_MUSIC_Continue(void) JF(MUSIC_Continue);
void JF_MUSIC_Pause(void) JF(MUSIC_Pause);
int JF_MUSIC_StopSong(void) JF(MUSIC_StopSong);
int JF_MUSIC_PlaySong(void *song, unsigned int length, int loopflag)
	JF(MUSIC_PlaySong);
void JF_MUSIC_SetSongTime(unsigned int milliseconds) JF(MUSIC_SetSongTime);
void JF_MUSIC_GetSongPosition(jf_songposition *pos) JF(MUSIC_GetSongPosition);
int JF_MUSIC_FadeVolume(int tovolume, int milliseconds) JF(MUSIC_FadeVolume);
int JF_MUSIC_FadeActive(void) JF(MUSIC_FadeActive);
extern int JF_MUSIC_ErrorCode JF(MUSIC_ErrorCode);

/* Off, the GUS and the chip: the menu's ADLIB MUSIC between the two */
const int num_music_modules = 3;

unsigned char *music_songdata = NULL;
size_t music_songdatasize = 0;
int music_loopflag = MUSIC_PlayOnce;

/* Kept in the configuration file, as Taradino writes it, with its default:
 * unused here, but an empty value is a line its reader rejects */
char *soundfont_cfg = "soundfont.sf2";

static int started; /* the mode playing, 0 none */

/* Another mode, as Taradino's modules switch: the old one shut down, and
 * the song played again from its start on the new one */
int MUSIC_Init(int mode)
{
	int status;

	if (started == mode)
		return MUSIC_Ok;
	if (started)
	{
		JF_MUSIC_Shutdown();
		started = 0;
	}
	if (mode == 0)
		return MUSIC_Ok;

	status = MUSIC_Error;
	if (mode == 1)
		status = JF_MUSIC_Init(ASS_GUS, NULL);
	if (status != MUSIC_Ok)
		status = JF_MUSIC_Init(ASS_OPL3, NULL);
	if (status != MUSIC_Ok)
	{
		fprintf(stderr, "\n Couldn't start the music: %s",
				JF_MUSIC_ErrorString(JF_MUSIC_ErrorCode));
		return MUSIC_Error;
	}
	started = mode;
	if (music_songdata)
		JF_MUSIC_PlaySong(music_songdata, (unsigned int)music_songdatasize,
						  music_loopflag);
	return MUSIC_Ok;
}

int MUSIC_Shutdown(void)
{
	music_loopflag = MUSIC_PlayOnce;
	if (!started)
		return MUSIC_Ok;
	started = 0;
	return JF_MUSIC_Shutdown();
}

void MUSIC_SetVolume(int volume)
{
	if (started)
		JF_MUSIC_SetVolume(volume);
}

int MUSIC_SongPlaying(void)
{
	return started ? JF_MUSIC_SongPlaying() : __FX_FALSE;
}

void MUSIC_Continue(void)
{
	if (started)
		JF_MUSIC_Continue();
}

void MUSIC_Pause(void)
{
	if (started)
		JF_MUSIC_Pause();
}

int MUSIC_StopSong(void)
{
	music_songdata = NULL;
	music_songdatasize = 0;

	return started ? JF_MUSIC_StopSong() : MUSIC_Ok;
}

int MUSIC_PlaySong(unsigned char *song, int size, int loopflag)
{
	MUSIC_StopSong();

	if (size < 1)
	{
		return MUSIC_Error;
	}

	music_songdata = song;
	music_songdatasize = size;
	music_loopflag = loopflag;

	return started ? JF_MUSIC_PlaySong(song, (unsigned int)size, loopflag)
				   : MUSIC_Ok;
}

void MUSIC_SetSongTime(unsigned long milliseconds)
{
	if (started)
		JF_MUSIC_SetSongTime((unsigned int)milliseconds);
}

void MUSIC_GetSongPosition(songposition *pos)
{
	jf_songposition p = { 0 };

	if (started)
		JF_MUSIC_GetSongPosition(&p);
	pos->tickposition = p.tickposition;
	pos->milliseconds = p.milliseconds;
	pos->measure = p.measure;
	pos->beat = p.beat;
	pos->tick = p.tick;
}

int MUSIC_FadeVolume(int tovolume, int milliseconds)
{
	return started ? JF_MUSIC_FadeVolume(tovolume, milliseconds) : MUSIC_Ok;
}

int MUSIC_FadeActive(void)
{
	return started ? JF_MUSIC_FadeActive() : __FX_FALSE;
}
