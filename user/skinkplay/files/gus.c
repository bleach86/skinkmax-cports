/*
 * skinkplay: modules on the Gravis Ultrasound. libmikmod's GUS driver
 * (drv_ultra) opens the card, loads the module's samples into its memory,
 * fitting a module too big for it, and plays it from a thread of its own
 * on the card's timer; the card mixes. See skinkplay.h.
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
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <mikmod.h>

#include "skinkplay.h"

static int registered, open_;
static MODULE *module;
static int vol = 100;

static void copy_text(char *to, size_t n, const char *s)
{
	char *clean = s ? text_clean(s, strlen(s)) : NULL;

	snprintf(to, n, "%s", clean ? clean : "");
	free(clean);
}

int gusplay_start(const char *path, struct playing *p, char *err, size_t n)
{
	gusplay_stop();
	if (!registered) {
		MikMod_RegisterDriver(&drv_ultra);
		MikMod_RegisterAllLoaders();
		registered = 1;
	}
	if (!open_) {
		errno = 0;
		if (MikMod_Init("")) {
			snprintf(err, n, "The GUS: %s",
			         errno == EBUSY ? "another program is playing on it"
			                        : MikMod_strerror(MikMod_errno));
			return -1;
		}
		open_ = 1;
	}
	md_musicvolume = (UBYTE)(vol * 128 / 100);

	module = Player_Load(path, 64, 0);
	if (!module) {
		snprintf(err, n, "%s", MikMod_strerror(MikMod_errno));
		return -1;
	}
	/* To its end once: no jumping back, no starting again */
	module->loop = 0;
	module->wrap = 0;
	Player_Start(module);

	memset(p, 0, sizeof(*p));
	copy_text(p->title, sizeof(p->title), module->songname);
	copy_text(p->type, sizeof(p->type), module->modtype);
	p->channels = module->numchn;
	return 0;
}

void gusplay_stop(void)
{
	if (!module)
		return;
	Player_Stop();
	Player_Free(module);
	module = NULL;
}

void gusplay_close(void)
{
	gusplay_stop();
	if (open_) {
		MikMod_Exit();
		open_ = 0;
	}
}

int gusplay_ended(void)
{
	return module && !Player_Active();
}

void gusplay_pause(int paused)
{
	if (module && !Player_Paused() != !paused)
		Player_TogglePause();
}

void gusplay_volume(int percent)
{
	vol = percent;
	md_musicvolume = (UBYTE)(vol * 128 / 100);
}
