/*
 * kew on Skink Max: the song's details, where its cover would be. See
 * song_details.c.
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

#ifndef KEW_SONG_DETAILS_H
#define KEW_SONG_DETAILS_H

#include "common/model.h"

/* What path's file says of its sound (song_props.cpp): its sample rate
   and channels, its bit depth if its format is lossless, else 0, its bit
   rate in kb/s (0 if not known), and the format's name ("AAC" for an
   M4A's), empty if it isn't known; 0, or -1 if the file doesn't say */
int song_props(const char *path, int *rate, int *channels, int *bits,
               int *kbps, char *format, size_t n);

/* The details of the song playing, in the middle of region's rows */
void draw_song_details(const Model *model, k_Rect region, DrawBuffer *buf);

#endif
