/*
 * Cosmo-Engine on Skink Max: the game's sound, as its own code played it
 * (Cosmore, Scott Smitelli's reconstruction of the game's source:
 * game2.c's TimerInterruptService, AdLibService, SwitchMusic and
 * StopAdLibPlayback; game1.c's StartSound and PCSpeakerService), in
 * place of the engine's OPL emulator and its effects drawn as waves for
 * SDL_mixer:
 *
 *   timer    : the PC's timer at the rate the game set it to with an
 *              AdLib, 1192030 / 560 (a divisor of 2128), libskinkmax's;
 *              each tick the music's service, every fourth the
 *              speaker's
 *   music    : on the OPL3 (opl.c), its chunks written as they fall due
 *   speaker  : on a voice of the GUS (/dev/gus), libgus's gusspeaker.h,
 *              retuned as the speaker's timer was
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
#include <stdio.h>
#include <string.h>

#include <gusspeaker.h>
#include <libskinkmax.h>
#include "opl.h"
#include "sound.h"

/* SetInterruptRate(560): 1192030L / 560 */
#define TIMER_DIVISOR (1192030 / 560)
#define END_SOUND 0xffff

static pthread_mutex_t sound_lock = PTHREAD_MUTEX_INITIALIZER;
static int opl_open;

/* ------------------------------------------------------------- the music */

static const uint8_t *music_data_head, *music_data_ptr;
static uint32_t music_data_length, music_data_left;
static uint32_t music_tick_count, music_next_due;
static int enable_adlib;

/* AdLibService: every chunk that's due, then the next tick; at the end,
   from the start again */
static void adlib_service(void)
{
	if (!enable_adlib)
		return;

	while (music_data_left >= 4 && music_next_due <= music_tick_count)
	{
		const uint8_t *chunk = music_data_ptr;

		music_data_ptr += 4;
		music_next_due = music_tick_count + (chunk[2] | (chunk[3] << 8));
		SM_OplWrite(chunk[0], chunk[1]);
		music_data_left -= 4;
	}

	music_tick_count++;

	if (music_data_left < 4)
	{
		music_data_ptr = music_data_head;
		music_data_left = music_data_length;
		music_tick_count = music_next_due = 0;
	}
}

/* StopAdLibPlayback: the rhythm register zeroed, then 0xb1 to 0xba, as
   the game does it (0xb0, the first channel's key, is left on) */
static void stop_adlib_playback(void)
{
	int addr;

	if (opl_open)
	{
		SM_OplWrite(0xbd, 0);
		for (addr = 0; addr < 10; addr++)
			SM_OplWrite(addr + 0xb1, 0);
	}
	enable_adlib = 0;
}

void SM_MusicSet(const uint8_t *data, uint32_t length)
{
	pthread_mutex_lock(&sound_lock);
	stop_adlib_playback();
	music_data_ptr = music_data_head = data;
	music_data_length = music_data_left = length;
	music_next_due = 0;
	music_tick_count = 0;
	pthread_mutex_unlock(&sound_lock);
}

void SM_MusicOn(void)
{
	pthread_mutex_lock(&sound_lock);
	if (music_data_head)
		enable_adlib = 1;
	pthread_mutex_unlock(&sound_lock);
}

void SM_MusicOff(void)
{
	pthread_mutex_lock(&sound_lock);
	stop_adlib_playback();
	pthread_mutex_unlock(&sound_lock);
}

/* ----------------------------------------------------------- the speaker */

static int gus_ready;

/* The speaker's timer counts down from divisor at 1.193182 MHz: a tone
 * of 1193182 / divisor Hz; 0, the speaker off */
static void speaker(uint16_t divisor)
{
	gus_speaker_tone(divisor ? SM_PIT_RATE / divisor : 0);
}

static const uint16_t *active_sound;
static uint8_t active_sound_priority;
static int is_new_sound, enable_speaker;

/* StartSound */
void SM_SoundEffect(const uint16_t *samples, uint8_t priority)
{
	pthread_mutex_lock(&sound_lock);
	if (priority >= active_sound_priority)
	{
		active_sound_priority = priority;
		is_new_sound = 1;
		active_sound = samples;
		enable_speaker = 0;
	}
	pthread_mutex_unlock(&sound_lock);
}

/* PCSpeakerService: the sound's next divisor */
static void speaker_service(void)
{
	static unsigned sound_cursor;

	if (is_new_sound)
	{
		is_new_sound = 0;
		sound_cursor = 0;
		enable_speaker = 1;
	}

	if (active_sound && active_sound[sound_cursor] == END_SOUND)
	{
		enable_speaker = 0;
		active_sound_priority = 0;
		speaker(0);
	}

	if (enable_speaker)
	{
		speaker(active_sound[sound_cursor]);
		sound_cursor++;
	}
	else
	{
		speaker(0);
	}
}

/* ------------------------------------------------------------- the timer */

static int timer_running;

/* TimerInterruptService, with the AdLib's service running */
static void timer_tick(void)
{
	static unsigned count = 1;

	pthread_mutex_lock(&sound_lock);
	adlib_service();
	if (count % 4 == 0)
		speaker_service();
	count++;
	pthread_mutex_unlock(&sound_lock);
}

int SM_SoundStart(void)
{
	if (timer_running)
		return 0;
	opl_open = SM_OplOpen() == 0;
	gus_ready = gus_speaker_open() == 0;
	if (!gus_ready)
		fprintf(stderr, SKINKMAX_GAME ": no GUS: %s\n", strerror(errno));
	if (!opl_open && !gus_ready)
		return -1;
	if (SM_TimerStart(timer_tick, SM_PIT_NS(TIMER_DIVISOR)) != 0)
	{
		SM_SoundStop();
		return -1;
	}
	timer_running = 1;
	return 0;
}

void SM_SoundStop(void)
{
	if (timer_running)
	{
		SM_TimerStop();
		timer_running = 0;
	}
	if (opl_open)
	{
		SM_OplClose();
		opl_open = 0;
	}
	if (gus_ready)
	{
		gus_speaker_close();
		gus_ready = 0;
	}
}
