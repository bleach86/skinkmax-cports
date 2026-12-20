/*
 * libskinkmax: sound, through ALSA's default PCM. See libskinkmax.h. As
 * ScummVM's Skink Max port had it (its mixer manager): a thread of its
 * own fills a period (silence while paused) and writes it, the write
 * waiting while ALSA's buffer is full.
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

#define _GNU_SOURCE

#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <alsa/asoundlib.h>

#include "libskinkmax.h"

#define GAME program_invocation_short_name

static snd_pcm_t *pcm;
static pthread_t thread;
static int thread_running;
static volatile int stop, paused;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static int a_channels, a_period;
static void (*a_fill)(void *user, int16_t *buf, int frames);
static void *a_user;
static int16_t *a_buf;
static volatile uint64_t written; /* frames, since the PCM was opened */

static void *run(void *arg)
{
	(void)arg;
	while (!stop)
	{
		const int16_t *p = a_buf;
		snd_pcm_sframes_t left = a_period;

		pthread_mutex_lock(&lock);
		if (paused)
			memset(a_buf, 0, sizeof(*a_buf) * a_period * a_channels);
		else
			a_fill(a_user, a_buf, a_period);
		pthread_mutex_unlock(&lock);

		while (left > 0 && !stop)
		{
			snd_pcm_sframes_t n = snd_pcm_writei(pcm, p, left);

			if (n < 0)
			{
				if (snd_pcm_recover(pcm, (int)n, 1) < 0)
				{
					fprintf(stderr, "%s: ALSA: %s; sound stopped\n", GAME,
							snd_strerror((int)n));
					return NULL;
				}
				continue;
			}
			p += n * a_channels;
			left -= n;
			written += (uint64_t)n;
		}
	}
	return NULL;
}

/* The card's rates are asked for with ALSA's resampling off */
int SM_AudioRate(int rate)
{
	snd_pcm_t *p;
	snd_pcm_hw_params_t *hw;
	unsigned r = (unsigned)rate;

	if (snd_pcm_open(&p, "default", SND_PCM_STREAM_PLAYBACK, 0) < 0)
		return rate;
	snd_pcm_hw_params_alloca(&hw);
	if (snd_pcm_hw_params_any(p, hw) < 0 ||
		snd_pcm_hw_params_set_rate_resample(p, hw, 0) < 0 ||
		snd_pcm_hw_params_set_rate_near(p, hw, &r, NULL) < 0)
		r = (unsigned)rate;
	snd_pcm_close(p);
	return (int)r;
}

int SM_AudioOpen(int rate, int channels, int period, int periods,
				 void (*fill)(void *user, int16_t *buf, int frames),
				 void *user)
{
	int err;

	if (pcm)
		return 0;
	a_buf = malloc(sizeof(*a_buf) * period * channels);
	if (!a_buf)
		return -1;
	err = snd_pcm_open(&pcm, "default", SND_PCM_STREAM_PLAYBACK, 0);
	if (err >= 0)
	{
		err = snd_pcm_set_params(
			pcm, SND_PCM_FORMAT_S16, SND_PCM_ACCESS_RW_INTERLEAVED,
			(unsigned)channels, (unsigned)rate, 1,
			(unsigned)((long long)period * periods * 1000000 / rate));
		if (err < 0)
			snd_pcm_close(pcm);
	}
	if (err < 0)
	{
		fprintf(stderr, "%s: ALSA: %s; no sound\n", GAME, snd_strerror(err));
		pcm = NULL;
		free(a_buf);
		a_buf = NULL;
		return -1;
	}
	a_channels = channels;
	a_period = period;
	a_fill = fill;
	a_user = user;
	written = 0;
	stop = 0;
	thread_running = pthread_create(&thread, NULL, run, NULL) == 0;
	if (!thread_running)
	{
		fprintf(stderr, "%s: ALSA: no sound thread; no sound\n", GAME);
		SM_AudioClose();
		return -1;
	}
	return 0;
}

void SM_AudioClose(void)
{
	stop = 1;
	if (thread_running)
	{
		pthread_join(thread, NULL);
		thread_running = 0;
	}
	if (pcm)
	{
		snd_pcm_drop(pcm);
		snd_pcm_close(pcm);
		pcm = NULL;
	}
	free(a_buf);
	a_buf = NULL;
}

/* The frames written, less those ALSA still holds */
uint64_t SM_AudioPlayed(void)
{
	snd_pcm_sframes_t delay = 0;
	uint64_t w = written;

	if (!pcm)
		return 0;
	if (snd_pcm_delay(pcm, &delay) < 0 || delay < 0)
		delay = 0;
	return w > (uint64_t)delay ? w - (uint64_t)delay : 0;
}

void SM_AudioPause(int on)
{
	pthread_mutex_lock(&lock);
	paused = on;
	pthread_mutex_unlock(&lock);
}

void SM_AudioLock(void)
{
	pthread_mutex_lock(&lock);
}

void SM_AudioUnlock(void)
{
	pthread_mutex_unlock(&lock);
}
