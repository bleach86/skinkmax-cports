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
 * ALSA PCM output: the sound effects, through ALSA's default device
 * (libskinkmax's). Its sound thread takes the mixer's buffer a period at
 * a time, asking for the next division as each is used up, as the SDL
 * driver's callback does; silence while nothing plays. The driver's lock
 * is a recursive one of its own, as SDL's is, taken inside the thread's.
 */

#define _POSIX_C_SOURCE 200809L

#include "midifuncs.h"
#include "driver_alsa.h"
#include "asssys.h"
#include <libskinkmax.h>
#include <pthread.h>
#include <string.h>

#define PERIODS 4

enum {
    ALSAPCMErr_Error = -1,
    ALSAPCMErr_Ok    = 0,
    ALSAPCMErr_Uninitialised,
    ALSAPCMErr_Open
};

static int ErrorCode = ALSAPCMErr_Ok;
static int Initialised;
static int Playing;
static int SampleBytes;     /* bytes a frame */

static pthread_mutex_t mutex;

static char *MixBuffer;
static int MixBufferSize;
static int MixBufferCount;
static int MixBufferCurrent;
static int MixBufferUsed;
static void (*MixCallBack)(void);

int ALSADrv_PCM_GetError(void)
{
    return ErrorCode;
}

const char *ALSADrv_PCM_ErrorString(int ErrorNumber)
{
    switch (ErrorNumber) {
        case ALSAPCMErr_Error: return ALSADrv_PCM_ErrorString(ErrorCode);
        case ALSAPCMErr_Ok: return "ALSA PCM ok.";
        case ALSAPCMErr_Uninitialised: return "ALSA PCM uninitialised.";
        case ALSAPCMErr_Open: return "ALSA PCM: can't open the default device.";
        default: return "Unknown ALSA PCM error.";
    }
}

/* One period from the mixer's divisions, as driver_sdl.c's fillData */
static void fill(char *ptr, int remaining)
{
    while (remaining > 0) {
        if (MixBufferUsed == MixBufferSize) {
            MixCallBack();
            MixBufferUsed = 0;
            if (++MixBufferCurrent >= MixBufferCount) MixBufferCurrent = 0;
        }
        while (remaining > 0 && MixBufferUsed < MixBufferSize) {
            int len = MixBufferSize - MixBufferUsed;
            if (remaining < len) len = remaining;
            memcpy(ptr, MixBuffer + MixBufferCurrent * MixBufferSize + MixBufferUsed, len);
            ptr += len;
            MixBufferUsed += len;
            remaining -= len;
        }
    }
}

/* libskinkmax's thread's, unpaused only while playing */
static void playback(void *user, int16_t *buf, int frames)
{
    (void)user;
    pthread_mutex_lock(&mutex);
    fill((char *)buf, frames * SampleBytes);
    pthread_mutex_unlock(&mutex);
}

int ALSADrv_PCM_Init(int *mixrate, int *numchannels, int *samplebits, void *initdata)
{
    pthread_mutexattr_t attr;
    int rate, period;

    (void)initdata;
    if (Initialised) ALSADrv_PCM_Shutdown();

    /* The rate the game asks for, if the card plays it: the mixer works at
     * whatever it's told it has. About 11 ms a period */
    rate = SM_AudioRate(*mixrate);
    period = rate > 24000 ? 512 : rate > 12000 ? 256 : 128;

    /* Silence until playback begins */
    SM_AudioPause(1);
    if (SM_AudioOpen(rate, 2, period, PERIODS, playback, 0) != 0) {
        ErrorCode = ALSAPCMErr_Open;
        return ALSAPCMErr_Error;
    }

    *mixrate = rate;
    *numchannels = 2;
    *samplebits = 16;
    SampleBytes = 4;

    pthread_mutexattr_init(&attr);
    pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_RECURSIVE);
    pthread_mutex_init(&mutex, &attr);
    pthread_mutexattr_destroy(&attr);

    Initialised = 1;
    return ALSAPCMErr_Ok;
}

void ALSADrv_PCM_Shutdown(void)
{
    if (!Initialised) return;
    ALSADrv_PCM_StopPlayback();
    SM_AudioClose();
    pthread_mutex_destroy(&mutex);
    Initialised = 0;
}

int ALSADrv_PCM_BeginPlayback(char *BufferStart, int BufferSize, int NumDivisions, void (*CallBackFunc)(void))
{
    if (!Initialised) {
        ErrorCode = ALSAPCMErr_Uninitialised;
        return ALSAPCMErr_Error;
    }
    if (Playing) ALSADrv_PCM_StopPlayback();

    pthread_mutex_lock(&mutex);
    MixBuffer = BufferStart;
    MixBufferSize = BufferSize;
    MixBufferCount = NumDivisions;
    MixBufferCurrent = 0;
    MixBufferUsed = 0;
    MixCallBack = CallBackFunc;

    /* prime the buffer */
    MixCallBack();
    pthread_mutex_unlock(&mutex);

    Playing = 1;
    SM_AudioPause(0);
    return ALSAPCMErr_Ok;
}

void ALSADrv_PCM_StopPlayback(void)
{
    if (!Initialised || !Playing) return;
    SM_AudioPause(1);
    Playing = 0;
}

void ALSADrv_PCM_Lock(void)
{
    pthread_mutex_lock(&mutex);
}

void ALSADrv_PCM_Unlock(void)
{
    pthread_mutex_unlock(&mutex);
}
