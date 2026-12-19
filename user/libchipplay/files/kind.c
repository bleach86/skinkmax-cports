/*
 * libchipplay: which chip a file plays on, from its name and its first
 * bytes: where the GUS's and the OPL3's players take the same name, and
 * whether MikMod or AdPlug loads it. See chipplay.h.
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

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

#include "chipplay_int.h"

/* MikMod's loaders' names */
static const char *const mod_ext[] = {
	"mod", "m15", "mtm", "s3m", "stm", "stx", "xm",  "it",  "ult", "669",
	"far", "dsm", "med", "okt", "okta", "amf", "gdm", "imf", "umx", "uni",
	"gt2", NULL,
};

static int is_mod_ext(const char *ext)
{
	int i;

	for (i = 0; mod_ext[i]; i++)
		if (!strcasecmp(ext, mod_ext[i]))
			return 1;
	return 0;
}

static unsigned get16(const unsigned char *p)
{
	return p[0] | p[1] << 8;
}

/* A Scream Tracker 3 module with only AdLib instruments, which the OPL3
   plays and the GUS can't */
static int s3m_adlib_only(const char *path)
{
	unsigned char head[0x60], ins[0x14], pp[2];
	unsigned ordnum, insnum, i;
	int adlib = 0, sampled = 0;
	FILE *f = fopen(path, "rb");

	if (!f)
		return 0;
	if (fread(head, 1, sizeof(head), f) != sizeof(head) ||
	    memcmp(head + 0x2c, "SCRM", 4)) {
		fclose(f);
		return 0;
	}
	ordnum = get16(head + 0x20);
	insnum = get16(head + 0x22);
	for (i = 0; i < insnum && i < 256; i++) {
		if (fseek(f, 0x60 + ordnum + i * 2, SEEK_SET) ||
		    fread(pp, 1, 2, f) != 2 ||
		    fseek(f, (long)get16(pp) * 16, SEEK_SET) ||
		    fread(ins, 1, sizeof(ins), f) != sizeof(ins))
			break;
		if (ins[0] == 1 &&
		    (ins[0x10] | ins[0x11] << 8 | ins[0x12] << 16) != 0)
			sampled = 1;
		else if (ins[0] >= 2 && ins[0] <= 7)
			adlib = 1;
	}
	fclose(f);
	return adlib && !sampled;
}

/* Imago Orpheus's .imf, a module, has "IM10" where id Software's, AdLib
   music, has none */
static int imf_is_module(const char *path)
{
	unsigned char head[0x40];
	FILE *f = fopen(path, "rb");
	int is;

	if (!f)
		return 0;
	is = fread(head, 1, sizeof(head), f) == sizeof(head) &&
	     !memcmp(head + 0x3c, "IM10", 4);
	fclose(f);
	return is;
}

/* A module: the GUS's if MikMod knows it */
static int module(const char *path)
{
	return gusplay_knows(path) ? CHIP_GUS : 0;
}

/* AdLib music: the OPL3's if AdPlug loads it */
static int adlib(const char *path)
{
	return oplplay_knows(path) ? CHIP_OPL : 0;
}

static int kind_of_ext(const char *path, const char *ext)
{
	char dot[16];

	if (!strcasecmp(ext, "s3m"))
		return s3m_adlib_only(path) ? adlib(path) : module(path);
	if (!strcasecmp(ext, "imf"))
		return imf_is_module(path) ? module(path) : adlib(path);
	if (is_mod_ext(ext))
		return module(path);
	if (strlen(ext) + 2 > sizeof(dot))
		return 0;
	snprintf(dot, sizeof(dot), ".%s", ext);
	return chip_opl_has_extension(dot) ? adlib(path) : 0;
}

int chip_kind_name(const char *name, int adlib)
{
	const char *dot = strrchr(name, '.');
	char ext[16];

	if (!dot || dot == name || strlen(dot) >= sizeof(ext))
		return 0;
	if (adlib) {
		/* An AdLib folder's .s3m and .imf are AdLib music */
		if (!strcasecmp(dot + 1, "s3m") || !strcasecmp(dot + 1, "imf"))
			return CHIP_OPL;
		snprintf(ext, sizeof(ext), "%s", dot);
		return chip_opl_has_extension(ext) ? CHIP_OPL : 0;
	}
	return is_mod_ext(dot + 1) ? CHIP_GUS : 0;
}

static int kind_of(const char *path)
{
	const char *base = strrchr(path, '/'), *dot;
	char prefix[16];
	size_t len;
	int kind;

	base = base ? base + 1 : path;
	if ((dot = strrchr(base, '.')) && dot != base &&
	    (kind = kind_of_ext(path, dot + 1)))
		return kind;
	/* The Amiga's way round: mod.name */
	if ((dot = strchr(base, '.')) && (len = (size_t)(dot - base)) &&
	    len < sizeof(prefix)) {
		memcpy(prefix, base, len);
		prefix[len] = 0;
		if (is_mod_ext(prefix))
			return module(path);
	}
	return 0;
}

/* The last files asked about, as the players ask about a song several
   times: its loaders are read once */
#define KNOWN 16

static struct {
	char *path;
	struct timespec mtime;
	off_t size;
	int kind;
} known[KNOWN];
static int next_known;
static pthread_mutex_t known_lock = PTHREAD_MUTEX_INITIALIZER;

int chip_kind(const char *path)
{
	struct stat st;
	int i, kind;

	if (stat(path, &st) < 0 || !S_ISREG(st.st_mode))
		return 0;
	pthread_mutex_lock(&known_lock);
	for (i = 0; i < KNOWN; i++)
		if (known[i].path && !strcmp(known[i].path, path) &&
		    known[i].size == st.st_size &&
		    known[i].mtime.tv_sec == st.st_mtim.tv_sec &&
		    known[i].mtime.tv_nsec == st.st_mtim.tv_nsec) {
			kind = known[i].kind;
			pthread_mutex_unlock(&known_lock);
			return kind;
		}
	pthread_mutex_unlock(&known_lock);

	kind = kind_of(path);

	pthread_mutex_lock(&known_lock);
	free(known[next_known].path);
	known[next_known].path = strdup(path);
	known[next_known].mtime = st.st_mtim;
	known[next_known].size = st.st_size;
	known[next_known].kind = kind;
	next_known = (next_known + 1) % KNOWN;
	pthread_mutex_unlock(&known_lock);
	return kind;
}
