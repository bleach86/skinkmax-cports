/*
 * Skink Max: OpenTitus's game folder and music (skinkmax.c), its OPL on
 * the OPL3 (opl_skinkmax.c).
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or (at
 * your option) any later version.
 */

#ifndef SKINKMAX_H
#define SKINKMAX_H

/* In the player's game folder: the titus.conf to read, or NULL, said,
   if the game isn't there */
const char *skinkmax_config(void);

/* The music's data, malloc()ed, from the game's FOX.COM: its size, or -1,
   said */
int skinkmax_music(unsigned char **data);

#endif
