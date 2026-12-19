/*
 * libskinkmax: a DOS game's timer interrupt, as a thread. See
 * libskinkmax.h. Chocolate Keen's, Omnispeak's and Cosmo's Skink Max
 * ports each had a copy.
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

#include <errno.h>
#include <pthread.h>
#include <time.h>

#include "libskinkmax.h"

#define BEHIND_NS 50000000LL

static void (*timer_tick)(void);
static volatile uint64_t timer_ns;
static volatile int timer_running;
static pthread_t timer_thread;

/* Each tick counted, for SM_TimerWait */
static pthread_mutex_t tick_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t tick_cond;
static uint64_t ticks;

static long long now_ns(void)
{
	struct timespec now;

	clock_gettime(CLOCK_MONOTONIC, &now);
	return (long long)now.tv_sec * 1000000000LL + now.tv_nsec;
}

static void *timer_run(void *arg)
{
	struct timespec next;
	long long next_ns = now_ns();

	(void)arg;
	while (timer_running)
	{
		next_ns += (long long)timer_ns;
		next.tv_sec = (time_t)(next_ns / 1000000000LL);
		next.tv_nsec = (long)(next_ns % 1000000000LL);
		while (clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &next,
		                       NULL) == EINTR)
		{
		}
		timer_tick();

		pthread_mutex_lock(&tick_lock);
		ticks++;
		pthread_cond_broadcast(&tick_cond);
		pthread_mutex_unlock(&tick_lock);

		if (now_ns() - next_ns > BEHIND_NS)
			next_ns = now_ns();
	}
	return NULL;
}

int SM_TimerStart(void (*tick)(void), uint64_t ns)
{
	static int cond_made;
	pthread_condattr_t attr;

	if (timer_running || !tick || !ns)
		return -1;
	if (!cond_made)
	{
		pthread_condattr_init(&attr);
		pthread_condattr_setclock(&attr, CLOCK_MONOTONIC);
		pthread_cond_init(&tick_cond, &attr);
		pthread_condattr_destroy(&attr);
		cond_made = 1;
	}
	timer_tick = tick;
	timer_ns = ns;
	timer_running = 1;
	if (pthread_create(&timer_thread, NULL, timer_run, NULL) != 0)
	{
		timer_running = 0;
		return -1;
	}
	return 0;
}

void SM_TimerSetPeriod(uint64_t ns)
{
	if (ns)
		timer_ns = ns;
}

void SM_TimerWait(int ms)
{
	struct timespec until;
	uint64_t seen;

	if (!timer_running)
		return;
	clock_gettime(CLOCK_MONOTONIC, &until);
	until.tv_sec += ms / 1000;
	until.tv_nsec += (long)(ms % 1000) * 1000000L;
	if (until.tv_nsec >= 1000000000L)
	{
		until.tv_sec++;
		until.tv_nsec -= 1000000000L;
	}
	pthread_mutex_lock(&tick_lock);
	seen = ticks;
	while (ticks == seen &&
	       pthread_cond_timedwait(&tick_cond, &tick_lock, &until) == 0)
	{
	}
	pthread_mutex_unlock(&tick_lock);
}

void SM_TimerStop(void)
{
	if (!timer_running)
		return;
	timer_running = 0;
	pthread_join(timer_thread, NULL);
}
