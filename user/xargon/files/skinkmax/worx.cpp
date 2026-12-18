/*
 * Xargon on Skink Max: what the game asked of Mystic Software's WORX
 * library, its Sound Blaster driver (worx.h), on Skink Max's sound
 * hardware, in place of the port's OPL emulator and SDL:
 *
 *   music    : the CMF songs on the OPL3 (/dev/opl3), played by AdPlug's
 *              CMF player, which plays them as Creative's SBFMDRV did,
 *              through its real OPL (CRealopl), on a thread updating it
 *              at the song's own rate as the timer interrupt would; the
 *              songs loop, as SetLoopMode(1) has them
 *   sounds   : the VOC blocks the game makes of its sounds (MUSIC.C's
 *              getvoc: 8-bit, 1000000 / (256 - 96) = 6250 Hz) on a voice
 *              of the GUS (/dev/gus, libgus), as
 *              Skink Max's Heretic plays its sounds (skinkmax-cports
 *              user/heretic, src/i_gussound.c); one at a time, a sound
 *              stopping the one before, as the Sound Blaster's DSP plays
 *              one block. Each sound goes into the card's memory as it's
 *              first played, known again by its samples (the game reuses
 *              its five buffers for them)
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or (at
 * your option) any later version.
 */

#include <errno.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <adplug/cmf.h>
#include <adplug/fprovide.h>
#include <adplug/realopl.h>

#include "../src/include/worx.h"

/* gus.h's port calls under their own names: the game's (port.h) are the
   DOS ones */
#define outportb gus_outportb
#define inportb gus_inportb
#define outportw gus_outportw
#define inportw gus_inportw
extern "C" {
#include <dosgus.h>
}
#undef outportb
#undef inportb
#undef outportw
#undef inportw

extern "C" const char *xr_path(const char *name);

/* ------------------------------------------------------------ the music */

static pthread_mutex_t music_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t music_cond = PTHREAD_COND_INITIALIZER;
static pthread_t music_thread;
static int music_running;
static CRealopl *opl;
static CcmfPlayer *player;
static long long next_ns;

static long long now_ns(void)
{
	struct timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return (long long)t.tv_sec * 1000000000LL + t.tv_nsec;
}

/* The song's updates, each at the time the one before asked for */
static void *music_run(void *arg)
{
	pthread_mutex_lock(&music_lock);
	while (music_running) {
		struct timespec t;
		float refresh;

		if (!player) {
			pthread_cond_wait(&music_cond, &music_lock);
			continue;
		}
		player->update();
		refresh = player->getrefresh();
		if (refresh <= 0) refresh = 70;
		next_ns += (long long)(1000000000.0 / refresh);
		/* fallen far behind: from now on */
		if (now_ns() - next_ns > 50000000LL) next_ns = now_ns();
		t.tv_sec = (time_t)(next_ns / 1000000000LL);
		t.tv_nsec = (long)(next_ns % 1000000000LL);
		pthread_mutex_unlock(&music_lock);
		while (clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &t, NULL) == EINTR)
			;
		pthread_mutex_lock(&music_lock);
	}
	pthread_mutex_unlock(&music_lock);
	return NULL;
}

/* Every note off, as the port's StopSequence had it */
static void silence(void)
{
	int i;
	opl->write(0xbd, 0);
	for (i = 0; i < 9; i++) opl->write(0xb0 + i, 0);
}

/* ----------------------------------------------------------- the sounds */

#define VOC_RATE_BYTE 96
#define END_SILENCE 32
#define MAX_SOUNDS 64

typedef struct {
	uint32_t hash, len;
	unsigned int program, rate, last_used;
} sound_t;

static int gus_ok;
static sound_t sounds[MAX_SOUNDS];
static int num_sounds;
static unsigned int next_program = 1, use_counter;
static unsigned int voice_started;
static int voice_playing;

static uint32_t fnv1a(const uint8_t *p, uint32_t len)
{
	uint32_t h = 2166136261u;
	while (len--) h = (h ^ *p++) * 16777619u;
	return h;
}

static void free_program(sound_t *s)
{
	gus_instrument_t instrument;
	memset(&instrument, 0, sizeof(instrument));
	instrument.mode = GUS_INSTR_SIMPLE;
	instrument.number.instrument = s->program;
	gus_memory_free(&instrument);
	s->program = 0;
}

/* Into the card's memory, the sounds played longest ago making room
   until it fits; with the library's lock held */
static sound_t *load_sound(const uint8_t *samples, uint32_t len, unsigned int rate)
{
	uint32_t hash = fnv1a(samples, len);
	gus_instrument_t instrument;
	gus_layer_t layer;
	gus_wave_t wave;
	uint8_t *data;
	sound_t *s;
	int i;

	for (i = 0; i < num_sounds; i++)
		if (sounds[i].hash == hash && sounds[i].len == len && sounds[i].rate == rate)
			return &sounds[i];

	data = (uint8_t *)malloc(len + END_SILENCE);
	if (!data) return NULL;
	memcpy(data, samples, len);
	memset(data + len, 0x80, END_SILENCE);

	memset(&wave, 0, sizeof(wave));
	memset(&layer, 0, sizeof(layer));
	memset(&instrument, 0, sizeof(instrument));
	wave.format = GUS_WAVE_INVERT;
	wave.begin.ptr = data;
	wave.size = len + END_SILENCE;
	wave.loop_start = 0;
	wave.loop_end = wave.size << 4;
	layer.wave = &wave;
	instrument.mode = layer.mode = wave.mode = GUS_INSTR_SIMPLE;
	instrument.number.instrument = next_program;
	instrument.info.layer = &layer;

	while (num_sounds == MAX_SOUNDS || gus_memory_alloc(&instrument) != 0) {
		int oldest = -1;
		for (i = 0; i < num_sounds; i++)
			if (oldest < 0 || sounds[i].last_used < sounds[oldest].last_used)
				oldest = i;
		if (oldest < 0) {
			free(data);
			return NULL;
		}
		if (voice_playing) {
			gus_do_voice_stop(0, 0);
			gus_do_flush();
			voice_playing = 0;
		}
		free_program(&sounds[oldest]);
		sounds[oldest] = sounds[--num_sounds];
	}
	free(data);

	s = &sounds[num_sounds++];
	s->hash = hash;
	s->len = len;
	s->rate = rate;
	s->program = next_program++;
	return s;
}

/* ----------------------------------------------------- WORX's calls */

extern "C" {

void StartWorx(void)
{
	opl = new CRealopl();
	opl->init();
	music_running = 1;
	next_ns = now_ns();
	pthread_create(&music_thread, NULL, music_run, NULL);

	if (gus_open(0, 4096, 0) >= 0) {
		__gus_lock();
		gus_reset(1, 0);
		gus_do_tempo(140);
		__gus_unlock();
		gus_ok = 1;
	}
}

void CloseWorx(void)
{
	pthread_mutex_lock(&music_lock);
	music_running = 0;
	delete player;
	player = NULL;
	pthread_cond_signal(&music_cond);
	pthread_mutex_unlock(&music_lock);
	pthread_join(music_thread, NULL);
	opl->init();
	delete opl;
	opl = NULL;
}

int AdlibDetect(void)
{
	return 1;
}

int SetFMVolume(unsigned char left, unsigned char right)
{
	return 0;
}

int DSPReset(void)
{
	return gus_ok;
}

void DSPClose(void)
{
	if (!gus_ok) return;
	gus_close(0);
	gus_ok = 0;
}

int SetMasterVolume(unsigned char left, unsigned char right)
{
	return 0;
}

void SetLoopMode(int m)
{
}

void StopSequence(void)
{
	pthread_mutex_lock(&music_lock);
	delete player;
	player = NULL;
	if (opl) silence();
	pthread_mutex_unlock(&music_lock);
}

/* The song's path, for PlayCMFBlock: AdPlug reads the file itself */
char *GetSequence(char *f_name)
{
	return strdup(xr_path(f_name));
}

void PlayCMFBlock(char *seq)
{
	CcmfPlayer *p;

	pthread_mutex_lock(&music_lock);
	delete player;
	player = NULL;
	p = new CcmfPlayer(opl);
	if (p->load(seq, CProvider_Filesystem())) {
		player = p;
		next_ns = now_ns();
		pthread_cond_signal(&music_cond);
	} else {
		fprintf(stderr, "xargon: %s: not a CMF song\n", seq);
		delete p;
	}
	pthread_mutex_unlock(&music_lock);
	free(seq);
}

int VOCPlaying(void)
{
	int playing;

	if (!gus_ok) return 0;
	__gus_lock();
	if (voice_playing && gus.t1_ticks - voice_started >= 3 && !gus_get_voice_status(0))
		voice_playing = 0;
	playing = voice_playing;
	__gus_unlock();
	return playing;
}

/* One block of 8-bit samples (type 1), its length counting the rate and
   packing bytes before them, as a Sound Blaster driver reads it */
int PlayVOCBlock(char *voc, int volume)
{
	const uint8_t *v = (const uint8_t *)voc;
	uint32_t len;
	unsigned int rate;
	sound_t *s;

	if (!gus_ok) return -1;
	if (memcmp(voc, "Creative Voice File\x1A", 20) != 0) return -1;
	if (v[0x1a] != 1 || v[0x1f] != 0) return -1;
	len = v[0x1b] | (v[0x1c] << 8) | (v[0x1d] << 16);
	if (len <= 2) return -1;
	len -= 2;
	rate = 1000000 / (256 - v[0x1e]);

	__gus_lock();
	if (voice_playing) gus_do_voice_stop(0, 0);
	voice_playing = 0;
	s = load_sound(v + 0x20, len, rate);
	if (s) {
		s->last_used = ++use_counter;
		gus_do_voice_start(0, s->program, rate, volume * 0x3fff / 127, 7 << 10);
		voice_started = gus.t1_ticks;
		voice_playing = 1;
	}
	gus_do_flush();
	__gus_unlock();
	return 0;
}

} /* extern "C" */
