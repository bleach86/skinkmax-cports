/*
 * skinkplay: Skink Max's music player. Modules play on the Gravis
 * Ultrasound, the card mixing them (libmikmod's GUS driver); AdLib music
 * and VGM recordings of OPL2 and OPL3 chips play on the OPL3 (AdPlug,
 * writing the chip's registers). A curses screen: the music folders, the
 * tracks in the one picked, and what's playing.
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

#ifndef SKINKPLAY_H
#define SKINKPLAY_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Which chip a track plays on */
enum { KIND_GUS = 1, KIND_OPL = 2 };

/* A track's length isn't known yet, or can't be */
#define LENGTH_UNKNOWN (-1)
#define LENGTH_NONE (-2)

struct track {
	char *path; /* the file */
	char *name; /* its name to show: decoded, without its extension */
	int kind;
	int folder; /* the library's folder it's in */
	/* From the info thread, under info_lock */
	int length_ms;
	char *title, *author;
	/* It wouldn't play */
	int failed;
};

struct folder {
	char *name; /* its path under the library's top, or the top's name */
	struct track **tracks;
	int n;
};

struct library {
	char *root;
	struct folder *folders;
	int n;
	struct track **all; /* every track, for searching */
	int nall;
};

/* What a chip is playing, as its player knows it */
struct playing {
	char title[160];
	char author[160];
	char type[96]; /* the format, as the player names it */
	int channels;  /* the module's, or 0 */
};

/* ------------------------------------------------------------- library */

/* Every folder under root with something playable in it */
void library_scan(struct library *lib, const char *root);
/* The kind of player for path, from its name and, where two players take
   the same name, its first bytes; 0 if neither plays it */
int library_kind(const char *path);

/* ---------------------------------------------------------------- text */

/* s as UTF-8 to show: kept if it's UTF-8, else taken as code page 437
   (DOS's, which most modules' and AdLib songs' names are in); control
   characters made spaces, the ends trimmed. Freed by the caller */
char *text_clean(const char *s, size_t len);
/* Natural order, case ignored: "Track 2" before "Track 10" */
int text_compare(const char *a, const char *b);
/* Whether s contains what, case ignored */
int text_contains(const char *s, const char *what);

/* ------------------------------------------------- the GUS: modules */

/* path playing on the card, opened if it isn't: 0, or -1 with err */
int gusplay_start(const char *path, struct playing *p, char *err, size_t n);
/* The module stopped; the card kept */
void gusplay_stop(void);
/* The card closed for others */
void gusplay_close(void);
int gusplay_ended(void);
void gusplay_pause(int paused);
/* 0 to 100, as amplitude */
void gusplay_volume(int percent);

/* ------------------------------------------- the OPL3: AdLib and VGM */

/* Whether AdPlug has a player for files ending ext (".rad") */
int oplplay_has_extension(const char *ext);
int oplplay_start(const char *path, struct playing *p, char *err, size_t n);
void oplplay_stop(void);
void oplplay_close(void);
int oplplay_ended(void);
void oplplay_pause(int paused);
void oplplay_volume(int percent);
/* Length, title and author without the chip: 0, or -1 */
int oplplay_info(const char *path, int *length_ms, char **title,
             char **author);

/* -------------------------------------------------------- track info */

extern void info_lock(void);
extern void info_unlock(void);
/* The thread filling in lengths, titles and authors */
void info_start(void);
/* What to look at first: the track playing, then list (the tracks on
   screen); both may be NULL. Under info_lock */
void info_want(struct track *now, struct track **list, int n);
/* Module info (libopenmpt): 0, or -1 */
int mod_info(const char *path, int *length_ms, char **title,
             char **author);

#ifdef __cplusplus
}
#endif

#endif
