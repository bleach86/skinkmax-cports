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
 * libskinkmax's timer, at the rate the game programs the PIT's timer 0
 * (140 Hz, or 560 Hz with the music on). The PC speaker's tones are on a
 * voice of the GUS (/dev/gus), libgus's gusspeaker.h, retuned as the
 * speaker's timer was.
 */

#include <errno.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <gusspeaker.h>
#include <libopl3.h>
#include <libskinkmax.h>

#include "id_sd.h"
#include "id_us.h"
#include "ck_cross.h"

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

static bool sd_sm_gusOpen;

static void SD_SM_GUSOpen(void)
{
	sd_sm_gusOpen = gus_speaker_open() == 0;
	if (!sd_sm_gusOpen)
		CK_Cross_LogMessage(CK_LOG_MSG_WARNING, "No GUS: %s\n", strerror(errno));
}

static void SD_SM_GUSClose(void)
{
	if (!sd_sm_gusOpen)
		return;
	gus_speaker_close();
	sd_sm_gusOpen = false;
}

/* The speaker's timer counts down from divisor at 1.193182 MHz: a tone
 * of 1193182 / divisor Hz */
static void SD_SM_PCSpkOn(bool on, int divisor)
{
	gus_speaker_tone((on && divisor > 0) ? SM_PIT_RATE / divisor : 0);
}

/* The timer interrupt */

void SDL_t0Service(void);

static pthread_mutex_t sd_sm_soundMutex = PTHREAD_MUTEX_INITIALIZER;
static bool sd_sm_mutexLocked;
static bool sd_sm_timerRunning;
// 0 counts 65536: the PC's 18.2 Hz, until the game sets its rate
static uint16_t sd_sm_timerDivisor = 0;

static void SD_SM_SetTimer0(int16_t int_8_divisor)
{
	sd_sm_timerDivisor = (uint16_t)int_8_divisor;
	SM_TimerSetPeriod(SM_PIT_NS(sd_sm_timerDivisor));
}

static void SD_SM_Tick(void)
{
	pthread_mutex_lock(&sd_sm_soundMutex);
	SDL_t0Service();
	pthread_mutex_unlock(&sd_sm_soundMutex);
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
	SM_TimerWait(2);
}

static void SD_SM_Startup(void)
{
	SD_SM_OPLOpen();
	SD_SM_GUSOpen();

	if (SM_TimerStart(SD_SM_Tick, SM_PIT_NS(sd_sm_timerDivisor)) != 0)
		Quit("Couldn't start the sound's timer");
	sd_sm_timerRunning = true;
}

static void SD_SM_Shutdown(void)
{
	if (sd_sm_timerRunning)
	{
		SM_TimerStop();
		sd_sm_timerRunning = false;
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
