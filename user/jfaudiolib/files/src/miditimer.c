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
 * The song's timing for the MIDI drivers: see miditimer.h.
 */

#define _GNU_SOURCE

#include "miditimer.h"
#include <stddef.h>
#include "_midi.h"
#include <pthread.h>
#include <time.h>

static pthread_mutex_t mutex;
static pthread_t thread;
static int threadRunning;
static volatile int threadQuit;
static void (*threadService)(void);
static volatile long long tickNs = 1000000;  /* the service routine's period */

void MIDITimer_Init(void)
{
    pthread_mutexattr_t attr;

    pthread_mutexattr_init(&attr);
    pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_RECURSIVE);
    pthread_mutex_init(&mutex, &attr);
    pthread_mutexattr_destroy(&attr);
}

void MIDITimer_Shutdown(void)
{
    MIDITimer_Stop();
    pthread_mutex_destroy(&mutex);
}

/* The longest sleep, so a song's stopped without a wait */
#define MAX_SLEEP_NS 20000000

static void *threadProc(void *arg)
{
    struct timespec next;
    int ticks = 1;

    (void)arg;
    clock_gettime(CLOCK_MONOTONIC, &next);
    while (!threadQuit) {
        struct timespec now;
        long long behind;

        next.tv_nsec += ticks * tickNs;
        while (next.tv_nsec >= 1000000000) {
            next.tv_nsec -= 1000000000;
            next.tv_sec++;
        }
        clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &next, 0);

        pthread_mutex_lock(&mutex);
        while (ticks-- > 0) threadService();
        ticks = 1 + _MIDI_IdleTicks(MAX_SLEEP_NS / tickNs);
        pthread_mutex_unlock(&mutex);

        /* Far behind (the system was busy): start again from now, rather
           than play the missed ticks all at once */
        clock_gettime(CLOCK_MONOTONIC, &now);
        behind = (now.tv_sec - next.tv_sec) * 1000000000LL + (now.tv_nsec - next.tv_nsec);
        if (behind > 100000000LL) next = now;
    }
    return 0;
}

int MIDITimer_Start(void (*service)(void))
{
    MIDITimer_Stop();

    threadService = service;
    threadQuit = 0;
    if (pthread_create(&thread, 0, threadProc, 0) != 0)
        return -1;
    threadRunning = 1;
    return 0;
}

void MIDITimer_Stop(void)
{
    if (!threadRunning) return;
    threadQuit = 1;
    pthread_join(thread, 0);
    threadRunning = 0;
}

void MIDITimer_SetTempo(int tempo, int division)
{
    long long tps = (long long)tempo * division / 60;

    tickNs = 1000000000LL / (tps > 0 ? tps : 1);
}

void MIDITimer_Lock(void)
{
    pthread_mutex_lock(&mutex);
}

void MIDITimer_Unlock(void)
{
    pthread_mutex_unlock(&mutex);
}
