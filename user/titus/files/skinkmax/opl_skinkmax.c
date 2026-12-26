/*
 * Skink Max: Chocolate Doom 1.6.0's OPL library's calls (opl/opl.h), the
 * ones OpenTitus makes, on Skink Max's own OPL3 through libopl3, in
 * place of upstream's prebuilt library and its emulator. The chip's
 * ports are as an AdLib's at 0x388 (port_base is ignored); a register's
 * write waits as Chocolate Doom's does, 6 reads of the status port after
 * the address and 24 after the value. The callbacks are run, as there,
 * by a thread of their own, each at its time, under the lock
 * OPL_Lock takes: a callback's own callback is timed from its time, so
 * the music keeps its tempo however late the thread wakes.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or (at
 * your option) any later version.
 */

#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <time.h>

#include <libopl3.h>

#include "opl.h"

#define CALLBACKS 16

static struct
{
	opl_callback_t callback;
	void *data;
	uint64_t due; /* us */
} s_queue[CALLBACKS];
static int s_count;

static pthread_mutex_t s_lock;
static pthread_cond_t s_wake;
static pthread_t s_thread;
static int s_running;
/* the time the callback running was due, or 0 outside one */
static uint64_t s_now;

static uint64_t micros(void)
{
	struct timespec t;

	clock_gettime(CLOCK_MONOTONIC, &t);
	return (uint64_t)t.tv_sec * 1000000u + (uint64_t)t.tv_nsec / 1000u;
}

static void *timer_thread(void *arg)
{
	(void)arg;
	pthread_mutex_lock(&s_lock);
	while (s_running)
	{
		int i, first = 0;
		uint64_t now;

		if (!s_count)
		{
			pthread_cond_wait(&s_wake, &s_lock);
			continue;
		}
		for (i = 1; i < s_count; i++)
			if (s_queue[i].due < s_queue[first].due)
				first = i;
		now = micros();
		if (s_queue[first].due > now)
		{
			uint64_t due = s_queue[first].due;
			struct timespec t;

			/* the condition's clock is CLOCK_MONOTONIC's */
			t.tv_sec = (time_t)(due / 1000000u);
			t.tv_nsec = (long)(due % 1000000u) * 1000;
			pthread_cond_timedwait(&s_wake, &s_lock, &t);
			continue;
		}
		{
			opl_callback_t callback = s_queue[first].callback;
			void *data = s_queue[first].data;

			s_now = s_queue[first].due;
			s_queue[first] = s_queue[--s_count];
			callback(data);
			s_now = 0;
		}
	}
	pthread_mutex_unlock(&s_lock);
	return NULL;
}

int OPL_Init(unsigned int port_base)
{
	pthread_mutexattr_t ma;
	pthread_condattr_t ca;

	(void)port_base;
	if (opl3_open() < 0)
	{
		fprintf(stderr, "OPL_Init: /dev/opl3: %s\n", strerror(errno));
		return 0;
	}
	/* taken again by a callback that takes it: SDL's audio lock's way */
	pthread_mutexattr_init(&ma);
	pthread_mutexattr_settype(&ma, PTHREAD_MUTEX_RECURSIVE);
	pthread_mutex_init(&s_lock, &ma);
	pthread_mutexattr_destroy(&ma);
	pthread_condattr_init(&ca);
	pthread_condattr_setclock(&ca, CLOCK_MONOTONIC);
	pthread_cond_init(&s_wake, &ca);
	pthread_condattr_destroy(&ca);
	s_count = 0;
	s_running = 1;
	if (pthread_create(&s_thread, NULL, timer_thread, NULL))
	{
		s_running = 0;
		opl3_close();
		return 0;
	}
	return 1;
}

void OPL_Shutdown(void)
{
	if (!s_running)
		return;
	pthread_mutex_lock(&s_lock);
	s_running = 0;
	s_count = 0;
	pthread_cond_signal(&s_wake);
	pthread_mutex_unlock(&s_lock);
	pthread_join(s_thread, NULL);
	opl3_close();
}

void OPL_SetSampleRate(unsigned int rate)
{
	/* the chip's own */
	(void)rate;
}

void OPL_WritePort(opl_port_t port, unsigned int value)
{
	opl3_out(port, value);
}

unsigned int OPL_ReadPort(opl_port_t port)
{
	return opl3_in(port);
}

void OPL_WriteRegister(int reg, int value)
{
	opl3_write((unsigned)reg, (unsigned)value, 6, 24);
}

void OPL_SetCallback(unsigned int ms, opl_callback_t callback, void *data)
{
	if (!s_running)
		return;
	pthread_mutex_lock(&s_lock);
	if (s_count < CALLBACKS)
	{
		s_queue[s_count].callback = callback;
		s_queue[s_count].data = data;
		s_queue[s_count].due = (s_now ? s_now : micros()) + ms * 1000u;
		s_count++;
		pthread_cond_signal(&s_wake);
	}
	pthread_mutex_unlock(&s_lock);
}

void OPL_ClearCallbacks(void)
{
	if (!s_running)
		return;
	pthread_mutex_lock(&s_lock);
	s_count = 0;
	pthread_mutex_unlock(&s_lock);
}

void OPL_Lock(void)
{
	if (s_running)
		pthread_mutex_lock(&s_lock);
}

void OPL_Unlock(void)
{
	if (s_running)
		pthread_mutex_unlock(&s_lock);
}
