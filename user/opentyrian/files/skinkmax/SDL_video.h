/*
 * OpenTyrian on Skink Max: SDL 2's surfaces, the game's own (video.c),
 * after the rest of SDL 2's calls (libskinkmax-sdl's SDL.h, which
 * includes this). The game draws 8-bit 320x200 frames into plain
 * memory. The names, numbers and structures are SDL 2's, as far as the
 * game sees them.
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

#ifdef __cplusplus
extern "C" {
#endif

/* ---------------------------------------------------------------- surfaces */

typedef struct SDL_Color
{
	Uint8 r, g, b, a;
} SDL_Color;

typedef struct SDL_PixelFormat
{
	Uint32 format;
	Uint8 BitsPerPixel;
	Uint8 BytesPerPixel;
} SDL_PixelFormat;

typedef struct SDL_Rect
{
	int x, y;
	int w, h;
} SDL_Rect;

/* 8 bits a pixel only, as the game's are */
typedef struct SDL_Surface
{
	Uint32 flags;
	SDL_PixelFormat *format;
	int w, h;
	int pitch;
	void *pixels;
} SDL_Surface;

typedef struct SDL_Texture SDL_Texture;

#define SDL_MUSTLOCK(s) 0

SDL_Surface *SDL_CreateRGBSurface(Uint32 flags, int width, int height,
								  int depth, Uint32 Rmask, Uint32 Gmask,
								  Uint32 Bmask, Uint32 Amask);
void SDL_FreeSurface(SDL_Surface *surface);
int SDL_FillRect(SDL_Surface *dst, const SDL_Rect *rect, Uint32 color);
int SDL_BlitSurface(SDL_Surface *src, const SDL_Rect *srcrect,
					SDL_Surface *dst, SDL_Rect *dstrect);
/* 0xRRGGBB, whatever the format */
Uint32 SDL_MapRGB(const SDL_PixelFormat *format, Uint8 r, Uint8 g, Uint8 b);

int SDL_GetNumVideoDisplays(void);

#ifdef __cplusplus
}
#endif

#endif
