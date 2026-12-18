/*
 Copyright (C) 2026 Skink Max

 This program is free software; you can redistribute it and/or
 modify it under the terms of the GNU General Public License
 as published by the Free Software Foundation; either version 2
 of the License, or (at your option) any later version.

 This program is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.

 See the GNU General Public License for more details.
 */

/**
 * The music on Skink Max's OPL3, through libopl3 (/dev/opl3). The
 * notes are played by Apogee's own AL_MIDI (al_midi.c), set up as the
 * Apogee Sound System's MUSIC_InitFM sets it up for an FM card; the
 * song's events are timed by a thread calling the MIDI service routine
 * tempo * division / 60 times a second, as the sound system's timer
 * interrupt did.
 */

#define _GNU_SOURCE

#include "midifuncs.h"
#include "driver_opl3.h"
#include "al_midi.h"
#include "asssys.h"
#include <errno.h>
#include <pthread.h>
#include <string.h>
#include <time.h>
#include <libopl3.h>

enum {
    OPL3Err_Error = -1,
    OPL3Err_Ok    = 0,
    OPL3Err_Open,
    OPL3Err_NotDetected,
    OPL3Err_PlayThread
};

static int ErrorCode = OPL3Err_Ok;
static int opened;  /* the chip, by OPL3Drv_MIDI_Init */

static pthread_mutex_t mutex;
static pthread_t thread;
static int threadRunning;
static volatile int threadQuit;
static void (*threadService)(void);
static volatile long long tickNs = 1000000;  /* the service routine's period */

int OPL3Drv_GetError(void)
{
    return ErrorCode;
}

const char *OPL3Drv_ErrorString(int ErrorNumber)
{
    switch (ErrorNumber) {
        case OPL3Err_Error: return OPL3Drv_ErrorString(ErrorCode);
        case OPL3Err_Ok: return "OPL3 ok.";
        case OPL3Err_Open: return "OPL3: can't open /dev/opl3.";
        case OPL3Err_NotDetected: return "OPL3: the chip didn't answer.";
        case OPL3Err_PlayThread: return "OPL3: can't start the playback thread.";
        default: return "Unknown OPL3 error.";
    }
}

int OPL3Drv_MIDI_Init(midifuncs *funcs, const char *params)
{
    pthread_mutexattr_t attr;

    (void)params;
    OPL3Drv_MIDI_Shutdown();
    memset(funcs, 0, sizeof(midifuncs));

    if (opl3_open() < 0) {
        ASS_Message("OPL3Drv: /dev/opl3: %s\n", strerror(errno));
        ErrorCode = OPL3Err_Open;
        return OPL3Err_Error;
    }

    if (!AL_DetectFM()) {
        opl3_close();
        ErrorCode = OPL3Err_NotDetected;
        return OPL3Err_Error;
    }
    opened = 1;

    pthread_mutexattr_init(&attr);
    pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_RECURSIVE);
    pthread_mutex_init(&mutex, &attr);
    pthread_mutexattr_destroy(&attr);

    /* MUSIC_InitFM's, for an FM card with no mixer: the sound system
       scales the channels' volumes itself */
    AL_Init();
    funcs->NoteOff           = AL_NoteOff;
    funcs->NoteOn            = AL_NoteOn;
    funcs->PolyAftertouch    = NULL;
    funcs->ControlChange     = AL_ControlChange;
    funcs->ProgramChange     = AL_ProgramChange;
    funcs->ChannelAftertouch = NULL;
    funcs->PitchBend         = AL_SetPitchBend;
    funcs->ReleasePatches    = NULL;
    funcs->LoadPatch         = NULL;
    funcs->SetVolume         = NULL;
    funcs->GetVolume         = NULL;

    return OPL3Err_Ok;
}

void OPL3Drv_MIDI_Shutdown(void)
{
    if (!opened) return;
    OPL3Drv_MIDI_HaltPlayback();
    AL_Shutdown();
    pthread_mutex_destroy(&mutex);
    opl3_close();
    opened = 0;
}

static void *threadProc(void *arg)
{
    struct timespec next;

    (void)arg;
    clock_gettime(CLOCK_MONOTONIC, &next);
    while (!threadQuit) {
        struct timespec now;
        long long behind;

        next.tv_nsec += tickNs;
        while (next.tv_nsec >= 1000000000) {
            next.tv_nsec -= 1000000000;
            next.tv_sec++;
        }
        clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &next, 0);

        pthread_mutex_lock(&mutex);
        threadService();
        pthread_mutex_unlock(&mutex);

        /* Far behind (the system was busy): start again from now, rather
           than play the missed ticks all at once */
        clock_gettime(CLOCK_MONOTONIC, &now);
        behind = (now.tv_sec - next.tv_sec) * 1000000000LL + (now.tv_nsec - next.tv_nsec);
        if (behind > 100000000LL) next = now;
    }
    return 0;
}

int OPL3Drv_MIDI_StartPlayback(void (*service)(void))
{
    OPL3Drv_MIDI_HaltPlayback();

    threadService = service;
    threadQuit = 0;
    if (pthread_create(&thread, 0, threadProc, 0) != 0) {
        ASS_Message("OPL3Drv: pthread_create returned error\n");
        ErrorCode = OPL3Err_PlayThread;
        return OPL3Err_Error;
    }
    threadRunning = 1;
    return OPL3Err_Ok;
}

void OPL3Drv_MIDI_HaltPlayback(void)
{
    if (!threadRunning) return;
    threadQuit = 1;
    pthread_join(thread, 0);
    threadRunning = 0;
}

void OPL3Drv_MIDI_SetTempo(int tempo, int division)
{
    long long tps = (long long)tempo * division / 60;

    tickNs = 1000000000LL / (tps > 0 ? tps : 1);
}

void OPL3Drv_MIDI_Lock(void)
{
    pthread_mutex_lock(&mutex);
}

void OPL3Drv_MIDI_Unlock(void)
{
    pthread_mutex_unlock(&mutex);
}
