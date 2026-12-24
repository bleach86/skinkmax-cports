/*
 * OpenJazz on Skink Max: SDL 2's 8-bit surfaces, the game's own, after the
 * rest of SDL 2's calls (libskinkmax-sdl's SDL.h, which includes this),
 * and the screen they're shown on. The game draws onto its 320x200 canvas
 * (video.cpp), which video.c puts in the framebuffer's 8-bit 320x200 mode,
 * the game's palette the hardware's. The names, numbers and structures
 * are SDL 2's, as far as the game sees them.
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

#define SDL_ALPHA_OPAQUE 255

typedef struct SDL_Palette
{
	int ncolors;
	SDL_Color *colors;
	Uint32 version; /* counted up as the colours change */
	int refcount;
} SDL_Palette;

/* 8 bits through a palette: the only surfaces there are */
#define SDL_PIXELFORMAT_INDEX8 0x13000801u

typedef struct SDL_PixelFormat
{
	Uint32 format;
	SDL_Palette *palette;
	Uint8 BitsPerPixel;
	Uint8 BytesPerPixel;
	Uint32 Rmask, Gmask, Bmask, Amask;
} SDL_PixelFormat;

typedef struct SDL_Rect
{
	int x, y;
	int w, h;
} SDL_Rect;

/* SDL keeps the colour key and the blit's map behind its own structures */
struct SM_BlitMap;

typedef struct SDL_Surface
{
	Uint32 flags;
	SDL_PixelFormat *format;
	int w, h;
	int pitch;
	void *pixels;
	SDL_Rect clip_rect;
	int has_key;
	Uint32 key;
	struct SM_BlitMap *map;
} SDL_Surface;

#define SDL_SWSURFACE 0
#define SDL_MUSTLOCK(s) 0

/* 8 bits only, its palette's 256 colours white, as SDL's are made */
SDL_Surface *SDL_CreateRGBSurfaceWithFormat(Uint32 flags, int width,
											int height, int depth,
											Uint32 format);
void SDL_FreeSurface(SDL_Surface *surface);
int SDL_LockSurface(SDL_Surface *surface);
void SDL_UnlockSurface(SDL_Surface *surface);
SDL_bool SDL_SetClipRect(SDL_Surface *surface, const SDL_Rect *rect);
int SDL_FillRect(SDL_Surface *dst, const SDL_Rect *rect, Uint32 color);
int SDL_FillRects(SDL_Surface *dst, const SDL_Rect *rects, int count,
				  Uint32 color);
/* As SDL's between 8-bit surfaces: the pixels as they are where the two
 * palettes are the same, each mapped to the nearest colour of the
 * destination's where they aren't; the source's colour key not drawn */
int SDL_BlitSurface(SDL_Surface *src, const SDL_Rect *srcrect,
					SDL_Surface *dst, SDL_Rect *dstrect);
int SDL_SetPaletteColors(SDL_Palette *palette, const SDL_Color *colors,
						 int firstcolor, int ncolors);
Uint32 SDL_MapRGB(const SDL_PixelFormat *format, Uint8 r, Uint8 g, Uint8 b);
int SDL_SetColorKey(SDL_Surface *surface, int flag, Uint32 key);
int SDL_GetColorKey(SDL_Surface *surface, Uint32 *key);

/* ----------------------------------------------------------------- screen */

/* Skink Max's own: the framebuffer in its 8-bit width x height mode, the
 * mouse's pointer over it; 0, or -1 with the reason in SDL_GetError */
int SM_ScreenOpen(int width, int height);
/* n of the hardware palette's colours from first, put in place as the
 * next picture is shown */
void SM_ScreenColors(const SDL_Color *colors, int first, int n);
/* A surface of the screen's size shown on it */
void SM_ScreenShow(const SDL_Surface *surface);

#ifdef __cplusplus
}
#endif

#endif
