/*
 * libchipplay: modules on the Gravis Ultrasound. libmikmod's GUS driver
 * (drv_ultra) opens the card, loads the module's samples into its memory,
 * fitting a module too big for it, and plays it from a thread of its own
 * on the card's timer; the card mixes. Their lengths, titles and authors
 * by libopenmpt, which plays them as MikMod does, from the first order
 * to the end. See chipplay.h.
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

#include <libopenmpt/libopenmpt.h>
#include <mikmod.h>

#include "chipplay_int.h"

/* Modules bigger than this aren't looked at */
#define MOD_MAX (64L << 20)

static int registered, open_;
static MODULE *module;
static int vol = 100;

static void copy_text(char *to, size_t n, const char *s)
{
	char *clean = s ? chip_text(s, strlen(s)) : NULL;

	snprintf(to, n, "%s", clean ? clean : "");
	free(clean);
}

static void register_all(void)
{
	if (!registered) {
		MikMod_RegisterDriver(&drv_ultra);
		MikMod_RegisterAllLoaders();
		registered = 1;
	}
}

/* Whether one of MikMod's loaders knows the file, from its header: the
   GUS can play it */
int gusplay_knows(const char *path)
{
	char *title;

	register_all();
	MikMod_errno = 0;
	title = Player_LoadTitle(path);
	if (title) {
		MikMod_free(title);
		return 1;
	}
	/* Known, with no title */
	return MikMod_errno == 0;
}

int gusplay_start(const char *path, struct chip_song *p, char *err, size_t n)
{
	gusplay_stop();
	register_all();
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

int gusplay_is_open(void)
{
	return open_;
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

static char *meta(openmpt_module *m, const char *key)
{
	const char *s = openmpt_module_get_metadata(m, key);
	char *clean = NULL;

	if (s && *s)
		clean = chip_text(s, strlen(s));
	openmpt_free_string(s);
	if (clean && !*clean) {
		free(clean);
		clean = NULL;
	}
	return clean;
}

int gusplay_info(const char *path, int *length_ms, char **title, char **author)
{
	openmpt_module *m;
	FILE *f = fopen(path, "rb");
	char *buf;
	long size;
	double secs;

	if (!f)
		return -1;
	if (fseek(f, 0, SEEK_END) || (size = ftell(f)) <= 0 ||
	    size > MOD_MAX || fseek(f, 0, SEEK_SET) ||
	    !(buf = malloc((size_t)size))) {
		fclose(f);
		return -1;
	}
	if (fread(buf, 1, (size_t)size, f) != (size_t)size) {
		fclose(f);
		free(buf);
		return -1;
	}
	fclose(f);

	m = openmpt_module_create_from_memory2(
		buf, (size_t)size, openmpt_log_func_silent, NULL,
		openmpt_error_func_ignore, NULL, NULL, NULL, NULL);
	free(buf);
	if (!m)
		return -1;
	/* From the first order to the end, as MikMod plays it */
	openmpt_module_select_subsong(m, 0);
	secs = openmpt_module_get_duration_seconds(m);
	*length_ms = secs > 0 ? (int)(secs * 1000.0) : CHIP_LENGTH_NONE;
	*title = meta(m, "title");
	*author = meta(m, "artist");
	openmpt_module_destroy(m);
	return 0;
}
