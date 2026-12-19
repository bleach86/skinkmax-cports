/*
 * libchipplay: music played by Skink Max's sound chips themselves.
 * Modules play on the Gravis Ultrasound, the card mixing them
 * (libmikmod's GUS driver); AdLib music and VGM recordings of OPL2 and
 * OPL3 chips play on the OPL3 (AdPlug, writing the chip's registers).
 * Which chip a file is for, its length, title and author, and its title
 * text made UTF-8.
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

#ifndef CHIPPLAY_H
#define CHIPPLAY_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Which chip a file plays on; 0, neither */
enum { CHIP_GUS = 1, CHIP_OPL = 2 };

/* A song's length when it never ends */
#define CHIP_LENGTH_NONE (-2)

/* What a chip is playing, as its player knows it */
struct chip_song {
	char title[160];
	char author[160];
	char type[96]; /* the format, as the player names it */
	int channels;  /* the module's, or 0 */
};

/* The chip for path, from its name and its first bytes: a module only
   if MikMod's loaders know it (Chiptracker's, for one, they don't), AdLib
   music only if one of AdPlug's players loads it (a .mus needs its
   instrument bank); 0 if neither plays it */
int chip_kind(const char *path);
/* The chip from name alone, a file in an AdLib folder (adlib) or not */
int chip_kind_name(const char *name, int adlib);
/* Whether AdPlug has a player for files ending ext (".rad") */
int chip_opl_has_extension(const char *ext);

/* Whether the chip (kind) can play now: 1 if this program has it or it
   opens, else 0 with the reason in err (another program has it) */
int chip_free(int kind, char *err, size_t n);
/* path playing on its chip (kind), the chip opened if it isn't: 0, or -1
   with the reason in err */
int chip_start(int kind, const char *path, struct chip_song *s, char *err,
               size_t n);
/* The song stopped, the chip kept */
void chip_stop(int kind);
/* The chip closed for other programs */
void chip_close(int kind);
/* Whether the song came to its end */
int chip_ended(int kind);
/* Whether the song is done: it came to its end, or it has played on far
   past its length (length_ms from chip_info), or, never ending, for ten
   minutes; elapsed_ms its time played, pauses left out */
int chip_done(int kind, int length_ms, int elapsed_ms);
void chip_pause(int kind, int paused);
/* 0 to 100, as amplitude */
void chip_volume(int kind, int percent);

/* Length (ms, or CHIP_LENGTH_NONE), title and author (NULL if none,
   freed by the caller) without the chip: 0, or -1 */
int chip_info(int kind, const char *path, int *length_ms, char **title,
              char **author);

/* s as UTF-8 to show: kept if it's UTF-8, else taken as code page 437
   (DOS's, which most modules' and AdLib songs' names are in); control
   characters made spaces, the ends trimmed. Freed by the caller */
char *chip_text(const char *s, size_t len);

#ifdef __cplusplus
}
#endif

#endif
