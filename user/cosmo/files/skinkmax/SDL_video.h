/*
 * Cosmo-Engine on Skink Max: SDL 2's video types the game names, after
 * the rest of SDL 2's calls (libskinkmax-sdl's SDL.h, which includes
 * this). The game draws its own 8-bit frames (video.c); SDL_Color is
 * its palette's entries.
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

#ifndef SKINKMAX_SDL_VIDEO_H
#define SKINKMAX_SDL_VIDEO_H

#include <SDL.h>

typedef struct SDL_Color
{
	Uint8 r, g, b, a;
} SDL_Color;

#endif
