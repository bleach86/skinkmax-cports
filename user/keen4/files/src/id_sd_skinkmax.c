/*
Omnispeak: A Commander Keen Reimplementation
Copyright (C) 2012 David Gow <david@ingeniumdigital.com>

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, write to the Free Software
Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.
*/

/* Skink Max: the sound on its core's own chips, as id_sd_liboplhw.c has
 * it on a real OPL. The AdLib's registers are the OPL3's (libopl3),
 * written as the game writes them; the timer interrupt (SDL_t0Service) is
 * a thread of its own, at the rate the game programs the PIT's timer 0
 * (140 Hz, or 560 Hz with the music on). The PC speaker's tones are a
 * looped square wave on a voice of the GUS's (/dev/gus, through libgus,
 * as the Skink Max ports of Chocolate Heretic and Wolfenstein 3D have
 * it), retuned as the speaker's timer was.
 */

#include <errno.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include <dosgus.h>
#include <libopl3.h>

#include "id_sd.h"
#include "id_us.h"
#include "ck_cross.h"

#define PC_PIT_RATE 1193182

/* The OPL3, through libopl3: the address port, then the data port, each
 * followed by reads of the status port as the AdLib's waits (Chocolate
 * Doom's OPL_WriteRegister), 6 and 35 as id_sd_dos.c's SD_DOS_alOut reads
 * it; bank 1 is the OPL3's second. Each access takes an ISA bus cycle's
 * time, as it did on a card, so the reads wait as the original's did.
 * libopl3's lock keeps the game's and the timer thread's writes apart. */

static void SD_SM_OPLWrite(int bank, uint8_t reg, uint8_t val)
{
	opl3_write(bank << 8 | reg, val, 6, 35);
}

static void SD_SM_alOut(uint8_t reg, uint8_t val)
{
	SD_SM_OPLWrite(0, reg, val);
}

/* As the original's AdLib after its detection: the second bank silenced
 * and the chip in its OPL2 mode, every register of the first zeroed, then
 * waveform select on */
static bool SD_SM_OPLOpen(void)
{
	if (opl3_open() < 0)
	{
		CK_Cross_LogMessage(CK_LOG_MSG_WARNING, "/dev/opl3: %s\n", strerror(errno));
		return false;
	}

	SD_SM_OPLWrite(1, 0x05, 0x01); // OPL3 mode, to reach the second bank
	SD_SM_OPLWrite(1, 0x04, 0x00); // no 4-operator channels
	for (int reg = 0xb0; reg <= 0xb8; reg++)
		SD_SM_OPLWrite(1, reg, 0x00); // keys off
	for (int reg = 0x20; reg <= 0xf5; reg++)
		SD_SM_OPLWrite(1, reg, 0x00);
	SD_SM_OPLWrite(1, 0x05, 0x00); // OPL2 mode

	for (int reg = 1; reg <= 0xf5; reg++)
		SD_SM_alOut(reg, 0);
	SD_SM_alOut(1, 0x20);
	SD_SM_alOut(8, 0);
	return true;
}

/* The kernel resets the chip as it's closed */
static void SD_SM_OPLClose(void)
{
	opl3_close();
}

static unsigned int SD_SM_Detect()
{
	return opl3_is_open() ? (SD_CARD_OPL2 | SD_CARD_OPL3) : 0;
}

static void SD_SM_SetOPL3(bool on)
{
	SD_SM_OPLWrite(1, 0x05, on ? 1 : 0);
	// Reset any 4-OP registers
	SD_SM_OPLWrite(1, 0x04, 0);
}

/* The PC speaker, on the GUS */

/* Timer 1's rate, at whose ticks the library's commands reach the card,
 * and the length of its queue */
#define GUS_TICKS_PER_SECOND 140
#define GUS_QUEUE_SIZE 4096
/* The fewest voices the card plays, at 44.1 kHz; the speaker's is the
 * first */
#define GUS_VOICES 14
#define PC_VOICE 0
/* One cycle of a square wave, played at this many times the tone's
 * frequency, at a quarter of full volume (Chocolate Doom's
 * SQUARE_WAVE_AMP, 0x2000 of 0x7fff) */
#define PC_WAVE_LENGTH 16
#define PC_VOLUME (16384 / 4)

static bool sd_sm_gusOpen;
static int sd_sm_pcFrequency; // what the voice plays, 0: silent

static void SD_SM_GUSOpen(void)
{
	uint8_t square[PC_WAVE_LENGTH];
	gus_wave_t wave;
	gus_layer_t layer;
	gus_instrument_t instrument;

	if (gus_open(0, GUS_QUEUE_SIZE, 0) < 0)
	{
		CK_Cross_LogMessage(CK_LOG_MSG_WARNING, "No GUS: %s\n", strerror(errno));
		return;
	}

	__gus_lock();
	gus_reset(GUS_VOICES, 0);
	gus_do_tempo(GUS_TICKS_PER_SECOND);

	for (int i = 0; i < PC_WAVE_LENGTH; i++)
		square[i] = i < PC_WAVE_LENGTH / 2 ? 0xff : 0x01;
	memset(&wave, 0, sizeof(wave));
	memset(&layer, 0, sizeof(layer));
	memset(&instrument, 0, sizeof(instrument));
	wave.format = GUS_WAVE_INVERT | GUS_WAVE_LOOP;
	wave.begin.ptr = square;
	wave.size = PC_WAVE_LENGTH;
	wave.loop_start = 0;
	wave.loop_end = wave.size << 4;
	layer.wave = &wave;
	instrument.mode = layer.mode = wave.mode = GUS_INSTR_SIMPLE;
	instrument.number.instrument = 1;
	instrument.info.layer = &layer;

	if (gus_memory_alloc(&instrument) == 0)
	{
		// Looping silently until the speaker sounds
		gus_do_voice_start(PC_VOICE, 1, 1000 * PC_WAVE_LENGTH, 0, 7 << 10);
		gus_do_flush();
		sd_sm_gusOpen = true;
	}
	__gus_unlock();

	if (!sd_sm_gusOpen)
	{
		gus_close(0);
		CK_Cross_LogMessage(CK_LOG_MSG_WARNING, "No room in the GUS's memory\n");
	}
}

static void SD_SM_GUSClose(void)
{
	if (!sd_sm_gusOpen)
		return;
	gus_close(0);
	sd_sm_gusOpen = false;
}

/* The speaker's timer counts down from divisor at 1.193182 MHz: a tone
 * of 1193182 / divisor Hz */
static void SD_SM_PCSpkOn(bool on, int divisor)
{
	int frequency = (on && divisor > 0) ? PC_PIT_RATE / divisor : 0;

	if (!sd_sm_gusOpen || frequency == sd_sm_pcFrequency)
		return;
	__gus_lock();
	if (frequency == 0)
		gus_do_voice_volume(PC_VOICE, 0);
	else
	{
		gus_do_voice_frequency(PC_VOICE, frequency * PC_WAVE_LENGTH);
		if (sd_sm_pcFrequency == 0)
			gus_do_voice_volume(PC_VOICE, PC_VOLUME);
	}
	gus_do_flush();
	__gus_unlock();
	sd_sm_pcFrequency = frequency;
}

/* The timer interrupt */

void SDL_t0Service(void);

static pthread_mutex_t sd_sm_soundMutex = PTHREAD_MUTEX_INITIALIZER;
static bool sd_sm_mutexLocked;
static pthread_mutex_t sd_sm_tickMutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t sd_sm_tickCond;
// 0 counts 65536: the PC's 18.2 Hz, until the game sets its rate
static volatile int sd_sm_timerDivisor = 0;
static volatile bool sd_sm_timerRunning;
static pthread_t sd_sm_timerThread;

static void SD_SM_SetTimer0(int16_t int_8_divisor)
{
	sd_sm_timerDivisor = (uint16_t)int_8_divisor;
}

static void *SD_SM_TimerThread(void *arg)
{
	struct timespec next, now;
	long long nextNs, nowNs;

	(void)arg;
	clock_gettime(CLOCK_MONOTONIC, &now);
	nextNs = (long long)now.tv_sec * 1000000000LL + now.tv_nsec;

	while (sd_sm_timerRunning)
	{
		int divisor = sd_sm_timerDivisor;
		nextNs += (long long)(divisor ? divisor : 0x10000) * 1000000000LL / PC_PIT_RATE;
		next.tv_sec = (time_t)(nextNs / 1000000000LL);
		next.tv_nsec = (long)(nextNs % 1000000000LL);
		while (clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &next, NULL) == EINTR)
		{
		}

		pthread_mutex_lock(&sd_sm_soundMutex);
		SDL_t0Service();
		pthread_mutex_unlock(&sd_sm_soundMutex);

		pthread_mutex_lock(&sd_sm_tickMutex);
		pthread_cond_broadcast(&sd_sm_tickCond);
		pthread_mutex_unlock(&sd_sm_tickMutex);

		// Fallen far behind (stopped in a debugger, say): from now on
		clock_gettime(CLOCK_MONOTONIC, &now);
		nowNs = (long long)now.tv_sec * 1000000000LL + now.tv_nsec;
		if (nowNs - nextNs > 50000000LL)
			nextNs = nowNs;
	}
	return NULL;
}

static void SD_SM_Lock()
{
	pthread_mutex_lock(&sd_sm_soundMutex);
	if (sd_sm_mutexLocked)
		Quit("Attempted sound system re-entry (locking an already locked mutex)");
	sd_sm_mutexLocked = true;
}

static void SD_SM_Unlock()
{
	if (!sd_sm_mutexLocked)
		Quit("Tried to unlock the already unlocked sound system mutex.");
	sd_sm_mutexLocked = false;
	pthread_mutex_unlock(&sd_sm_soundMutex);
}

/* Until the next tick, or 2 ms (a tick is at most 7 ms, but the game
 * looks again) */
static void SD_SM_WaitTick()
{
	struct timespec until;

	clock_gettime(CLOCK_MONOTONIC, &until);
	until.tv_nsec += 2000000;
	if (until.tv_nsec >= 1000000000L)
	{
		until.tv_sec++;
		until.tv_nsec -= 1000000000L;
	}
	pthread_mutex_lock(&sd_sm_tickMutex);
	pthread_cond_timedwait(&sd_sm_tickCond, &sd_sm_tickMutex, &until);
	pthread_mutex_unlock(&sd_sm_tickMutex);
}

static void SD_SM_Startup(void)
{
	pthread_condattr_t attr;

	pthread_condattr_init(&attr);
	pthread_condattr_setclock(&attr, CLOCK_MONOTONIC);
	pthread_cond_init(&sd_sm_tickCond, &attr);
	pthread_condattr_destroy(&attr);

	SD_SM_OPLOpen();
	SD_SM_GUSOpen();

	sd_sm_timerRunning = true;
	if (pthread_create(&sd_sm_timerThread, NULL, SD_SM_TimerThread, NULL) != 0)
		Quit("Couldn't start the sound's timer");
}

static void SD_SM_Shutdown(void)
{
	if (sd_sm_timerRunning)
	{
		sd_sm_timerRunning = false;
		pthread_join(sd_sm_timerThread, NULL);
	}
	SD_SM_OPLClose();
	SD_SM_GUSClose();
}

SD_Backend sd_sm_backend = {
	.startup = SD_SM_Startup,
	.shutdown = SD_SM_Shutdown,
	.lock = SD_SM_Lock,
	.unlock = SD_SM_Unlock,
	.alOut = SD_SM_alOut,
	.pcSpkOn = SD_SM_PCSpkOn,
	.setTimer0 = SD_SM_SetTimer0,
	.waitTick = SD_SM_WaitTick,
	.detect = SD_SM_Detect,
	.setOPL3 = SD_SM_SetOPL3,
};

SD_Backend *SD_Impl_GetBackend()
{
	return &sd_sm_backend;
}
