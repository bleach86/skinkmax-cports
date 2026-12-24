/*
 * OpenJazz on Skink Max: the music by libmikmod (music_mikmod.h). On the GUS,
 * libmikmod's driver (drv_ultra) opens the card, loads the module's
 * samples into its memory and plays it from a thread of its own on the
 * card's timer; the card mixes. Without one free, libmikmod's software
 * mixer, driven from the audio callback, as SDL_mixer drives it.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 */

#include "music_mikmod.h"

#include <errno.h>
#include <string.h>

#include <mikmod.h>

#include "io/log.h"

namespace
{
bool opened, card;
MODULE *module;
int volume = 50;
unsigned int tempo = 128;

// The module's tempo, so many BPM faster for the factor: the tempo
// it's written at made factor/128 as long a tick, as psmplug's. Jazz's
// songs set it once, at their start
void applyTempo()
{
	if (module)
		module->relspd =
			(SWORD)(module->inittempo * 128 / (int)tempo - module->inittempo);
}
} // namespace

namespace SkinkMaxMusic
{
bool open(int rate)
{
	if (opened)
		return true;
	// drv_ultra the first driver, drv_nos, for the software mixer, the
	// second
	MikMod_RegisterDriver(&drv_ultra);
	MikMod_RegisterDriver(&drv_nos);
	MikMod_RegisterAllLoaders();

	errno = 0;
	md_device = 1;
	if (MikMod_Init("") == 0)
	{
		card = true;
		LOG_INFO("Music on the Gravis Ultrasound");
	}
	else
	{
		LOG_WARN("No Gravis Ultrasound for the music (%s): mixed in software",
				 errno == EBUSY ? "another program is playing on it"
								: MikMod_strerror(MikMod_errno));
		md_device = 2;
		md_mixfreq = (UWORD)rate;
		md_mode = DMODE_16BITS | DMODE_STEREO | DMODE_SOFT_MUSIC |
				  DMODE_INTERP | DMODE_HQMIXER;
		if (MikMod_Init(""))
		{
			LOG_ERROR("No music: %s", MikMod_strerror(MikMod_errno));
			return false;
		}
		card = false;
	}
	opened = true;
	setVolume(volume);
	return true;
}

void close()
{
	stop();
	if (opened)
	{
		MikMod_Exit();
		opened = false;
	}
}

bool onCard()
{
	return opened && card;
}

bool play(const unsigned char *data, int size)
{
	stop();
	if (!opened)
		return false;
	module = Player_LoadMem(reinterpret_cast<const char *>(data), size, 64, 0);
	if (!module)
	{
		LOG_ERROR("Could not read the music: %s", MikMod_strerror(MikMod_errno));
		return false;
	}
	// round again at its end, from where it says; at its own tempo, as
	// psmplug starts each
	module->loop = 1;
	module->wrap = 1;
	tempo = 128;
	Player_Start(module);
	return true;
}

void stop()
{
	if (!module)
		return;
	Player_Stop();
	Player_Free(module);
	module = nullptr;
}

void pause(bool paused)
{
	if (module && !Player_Paused() != !paused)
		Player_TogglePause();
}

void setVolume(int v)
{
	volume = v < 0 ? 0 : v > 100 ? 100 : v;
	md_musicvolume = (UBYTE)(volume * 128 / 100);
}

void setTempo(unsigned int factor)
{
	tempo = factor < 1 ? 1 : factor > 256 ? 256 : factor;
	applyTempo();
}

void mix(unsigned char *stream, int len)
{
	if (opened && !card && module && !Player_Paused())
		VC_WriteBytes(reinterpret_cast<SBYTE *>(stream), (ULONG)len);
}
} // namespace SkinkMaxMusic
