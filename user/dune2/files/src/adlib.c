/** @file src/audio/adlib.c Skink Max's AdLib music and effects, on the OPL3. */

/*
 * OpenDUNE on Skink Max: the AdLib's music and effects, the .ADL files,
 * for driver.c and sound.c in place of MIDI's, as Dune II's AdLib driver
 * played them: AdPlug's Westwood ADL player (adlplay.cpp) on the core's
 * OPL3, ticked 72 times a second by libskinkmax's timer, on a thread of
 * its own, so the music keeps its time while the game's loop is busy;
 * its calls and the game's apart by a lock.
 *
 * As Dune Dynasty (dunedynasty, src/audio/adl/sound_adlib.cpp) plays
 * them: a track is the music's or an effect's number in the file, the
 * same as the MIDI files'; track 0 stops everything, track 1 fades the
 * music out.
 *
 * Copyright 2026 the Skink Max authors. This program is free software; you
 * can redistribute it and/or modify it under the terms of the GNU General
 * Public License version 2, as published by the Free Software Foundation,
 * as OpenDUNE is.
 */

#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <libopl3.h>
#include <libskinkmax.h>

#include "types.h"
#include "../file.h"
#include "../os/error.h"
#include "../os/strings.h"
#include "adlib.h"
#include "adlplay.h"

/* The player's rate */
#define TICK_NS        (1000000000ull / 72)
/* The tracks that stop everything and that fade the music out */
#define TRACK_STOP     0
#define TRACK_FADE     1

static pthread_mutex_t s_lock = PTHREAD_MUTEX_INITIALIZER;
static bool s_open;
static char s_filename[14];     /* the .ADL file the player has */
static volatile int s_playing;

static void AdLib_Tick(void)
{
	pthread_mutex_lock(&s_lock);
	s_playing = ADLPlay_Tick();
	pthread_mutex_unlock(&s_lock);
}

/* The timer's thread started with SIGALRM blocked, so that timer.c's
 * signal always comes to the game's thread, the one waiting for it */
int AdLib_Init(void)
{
	sigset_t alarm, old;
	int r;

	if (s_open) return 1;

	if (opl3_open() < 0) {
		Warning("/dev/opl3: %s: no AdLib music\n", strerror(errno));
		return 0;
	}

	sigemptyset(&alarm);
	sigaddset(&alarm, SIGALRM);
	pthread_sigmask(SIG_BLOCK, &alarm, &old);
	r = SM_TimerStart(AdLib_Tick, TICK_NS);
	pthread_sigmask(SIG_SETMASK, &old, NULL);
	if (r < 0) {
		Warning("No timer: no AdLib music\n");
		opl3_close();
		return 0;
	}

	s_open = true;
	return 1;
}

void AdLib_Uninit(void)
{
	if (!s_open) return;

	SM_TimerStop();
	ADLPlay_Free();
	opl3_close();
	s_filename[0] = '\0';
	s_playing = 0;
	s_open = false;
}

/* The .ADL file into the player, if it hasn't it: read out of the lock,
 * the music keeping on as it is. No file's name, the driver's file let
 * go, as between two songs, plays nothing, as MIDI's does: File_Open
 * would end the game */
static bool AdLib_Load(const char *filename)
{
	uint8 index;
	uint32 size;
	uint8 *data;
	int ok;

	if (filename == NULL || filename[0] == '\0') return false;
	if (strcasecmp(filename, s_filename) == 0) return true;

	index = File_Open(filename, FILE_MODE_READ);
	if (index == FILE_INVALID) return false;
	size = File_GetSize(index);
	data = malloc(size);
	if (data == NULL) {
		File_Close(index);
		return false;
	}
	File_Read(index, data, size);
	File_Close(index);

	pthread_mutex_lock(&s_lock);
	ok = ADLPlay_Load(data, size);
	s_playing = 0;
	pthread_mutex_unlock(&s_lock);
	free(data);

	if (!ok) {
		Warning("%s: not an AdLib file\n", filename);
		s_filename[0] = '\0';
		return false;
	}
	strncpy(s_filename, filename, sizeof(s_filename) - 1);
	return true;
}

void AdLib_PlayMusic(const char *filename, unsigned int track)
{
	if (!s_open || !AdLib_Load(filename)) return;

	pthread_mutex_lock(&s_lock);
	ADLPlay_Start(track);
	s_playing = 1;	/* until the player's next tick says */
	pthread_mutex_unlock(&s_lock);
}

void AdLib_PlaySound(const char *filename, unsigned int track, unsigned int volume)
{
	if (!s_open || !AdLib_Load(filename)) return;

	pthread_mutex_lock(&s_lock);
	ADLPlay_Add(track, volume);
	pthread_mutex_unlock(&s_lock);
}

/* Track 0 twice, as Dune Dynasty's haltTrack */
void AdLib_Stop(void)
{
	if (!s_open) return;

	pthread_mutex_lock(&s_lock);
	ADLPlay_Add(TRACK_STOP, 0xFF);
	ADLPlay_Add(TRACK_STOP, 0xFF);
	s_playing = 0;
	pthread_mutex_unlock(&s_lock);
}

void AdLib_FadeOut(void)
{
	if (!s_open) return;

	pthread_mutex_lock(&s_lock);
	ADLPlay_Add(TRACK_FADE, 0xFF);
	pthread_mutex_unlock(&s_lock);
}

int AdLib_IsPlaying(void)
{
	return s_open && s_playing;
}
